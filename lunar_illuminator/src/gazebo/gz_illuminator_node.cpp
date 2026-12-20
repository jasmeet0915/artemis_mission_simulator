// Copyright 2026 Jasmeet Singh
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "lunar_illuminator/gazebo/gz_illuminator_node.hpp"

#include <string>
#include <vector>

#include "lunar_illuminator/gazebo/gz_light.hpp"
#include "lunar_illuminator/sun_direction.hpp"

namespace lunar_illuminator
{
namespace gazebo
{

namespace
{
constexpr int kWarnThrottleMs = 5000;

gz::msgs::Color toColor(const std::vector<double> & rgba)
{
  // Alpha defaults to opaque if the parameter gives only RGB.
  gz::msgs::Color color;
  color.set_r(rgba.size() > 0 ? static_cast<float>(rgba[0]) : 0.0f);
  color.set_g(rgba.size() > 1 ? static_cast<float>(rgba[1]) : 0.0f);
  color.set_b(rgba.size() > 2 ? static_cast<float>(rgba[2]) : 0.0f);
  color.set_a(rgba.size() > 3 ? static_cast<float>(rgba[3]) : 1.0f);
  return color;
}
}  // namespace

GzIlluminatorNode::GzIlluminatorNode()
: rclcpp::Node("lunar_illuminator")
{
  const auto site_metadata_topic = this->declare_parameter<std::string>(
    "site_metadata_topic", "/mission/site_metadata");
  const auto sun_topic = this->declare_parameter<std::string>(
    "sun_topic", "/lunar_sky_tracker/sun");

  light_template_ = readLightParameters();

  // The mission manager latches site metadata, so match its durability or a
  // late-joining illuminator would never learn the world name.
  rclcpp::QoS metadata_qos{1};
  metadata_qos.transient_local();

  site_metadata_subscription_ =
    this->create_subscription<artemis_mission_interfaces::msg::SiteMetadata>(
    site_metadata_topic, metadata_qos,
    [this](const artemis_mission_interfaces::msg::SiteMetadata & msg) {
      this->onSiteMetadata(msg);
    });

  sun_subscription_ =
    this->create_subscription<artemis_mission_interfaces::msg::SkyObject>(
    sun_topic, 10,
    [this](const artemis_mission_interfaces::msg::SkyObject & msg) {
      this->onSkyObject(msg);
    });

  RCLCPP_INFO(
    this->get_logger(),
    "Lunar Illuminator waiting for site metadata on %s.",
    site_metadata_topic.c_str());
}

gz::msgs::Light GzIlluminatorNode::readLightParameters()
{
  // gz.msgs.Light zeroes every field it is not given, and Gazebo replaces the
  // light wholesale, so every field the sun needs is set here. The parameter
  // defaults mirror <light name="sun"> in the world SDFs (intensity 1.0 is
  // SDFormat's default; leaving it unset would black the sun out).

  // gz.msgs.Light stores these as float; ROS parameters are double.
  const auto float_param = [this](const std::string & name, double fallback) {
      return static_cast<float>(
        this->declare_parameter<double>(name, fallback));
    };

  gz::msgs::Light light;
  light.set_name(this->declare_parameter<std::string>("light_name", "sun"));
  light.set_type(gz::msgs::Light::DIRECTIONAL);
  light.set_intensity(float_param("intensity", 1.0));

  *light.mutable_diffuse() = toColor(
    this->declare_parameter<std::vector<double>>(
      "diffuse", {0.8, 0.8, 0.8, 1.0}));
  *light.mutable_specular() = toColor(
    this->declare_parameter<std::vector<double>>(
      "specular", {0.2, 0.2, 0.2, 1.0}));

  light.set_range(float_param("attenuation_range", 1000.0));
  light.set_attenuation_constant(float_param("attenuation_constant", 0.9));
  light.set_attenuation_linear(float_param("attenuation_linear", 0.01));
  light.set_attenuation_quadratic(float_param("attenuation_quadratic", 0.001));
  light.set_cast_shadows(this->declare_parameter<bool>("cast_shadows", true));

  return light;
}

void GzIlluminatorNode::onSiteMetadata(
  const artemis_mission_interfaces::msg::SiteMetadata & msg)
{
  // Metadata is latched and may be re-delivered; only act on a real change.
  if (msg.site_id == site_id_) {
    return;
  }

  const std::string world_name = worldNameForSite(msg.site_id);
  if (world_name.empty()) {
    RCLCPP_ERROR(
      this->get_logger(),
      "Site metadata carried an empty site_id; cannot resolve a world name.");
    return;
  }

  const std::string topic = lightConfigTopic(world_name);
  light_publisher_ = gz_node_.Advertise<gz::msgs::Light>(topic);
  if (!light_publisher_) {
    // Keep the node alive: Gazebo may simply not be up yet.
    RCLCPP_ERROR(
      this->get_logger(),
      "Could not advertise the light topic for world '%s'.",
      world_name.c_str());
    return;
  }

  site_id_ = msg.site_id;
  light_topic_ = topic;
  RCLCPP_INFO(
    this->get_logger(), "Illuminating '%s' via %s.",
    msg.display_name.c_str(), light_topic_.c_str());
}

void GzIlluminatorNode::onSkyObject(
  const artemis_mission_interfaces::msg::SkyObject & msg)
{
  if (!light_publisher_) {
    RCLCPP_WARN_THROTTLE(
      this->get_logger(), *this->get_clock(), kWarnThrottleMs,
      "Dropping sun updates until site metadata names the world.");
    return;
  }

  // Elevation below the horizon is ordinary geometry here; whoever owns scene
  // appearance decides what night should look like. The Sun direction is
  // already an ENU unit vector on the message, so we only negate it.
  const Vector3 direction = lightDirectionEnu(
    Vector3{msg.direction_enu.x, msg.direction_enu.y, msg.direction_enu.z});

  if (!light_publisher_.Publish(withDirection(light_template_, direction))) {
    RCLCPP_WARN_THROTTLE(
      this->get_logger(), *this->get_clock(), kWarnThrottleMs,
      "Failed to publish a light update on %s.",
      light_topic_.c_str());
  }
}

}  // namespace gazebo
}  // namespace lunar_illuminator
