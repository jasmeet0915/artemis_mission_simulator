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

#include "lunar_illuminator/gazebo/gazebo_illuminator.hpp"

#include <string>
#include <vector>

#include "lunar_illuminator/gazebo/gz_light.hpp"

namespace lunar_illuminator
{
namespace gazebo
{

namespace
{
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

GazeboIlluminator::GazeboIlluminator(rclcpp::Node & node)
: logger_(node.get_logger())
{
  // gz.msgs.Light zeroes every field it is not given, and Gazebo replaces the
  // light wholesale, so every field the sun needs is set here. The parameter
  // defaults mirror <light name="sun"> in the world SDFs (intensity 1.0 is
  // SDFormat's default; leaving it unset would black the sun out).

  // gz.msgs.Light stores these as float; ROS parameters are double.
  const auto float_param = [&node](const std::string & name, double fallback) {
      return static_cast<float>(
        node.declare_parameter<double>(name, fallback));
    };

  light_template_.set_name(node.declare_parameter<std::string>("light_name", "sun"));
  light_template_.set_type(gz::msgs::Light::DIRECTIONAL);
  light_template_.set_intensity(float_param("intensity", 1.0));

  *light_template_.mutable_diffuse() = toColor(
    node.declare_parameter<std::vector<double>>(
      "diffuse", {0.8, 0.8, 0.8, 1.0}));
  *light_template_.mutable_specular() = toColor(
    node.declare_parameter<std::vector<double>>(
      "specular", {0.2, 0.2, 0.2, 1.0}));

  light_template_.set_range(float_param("attenuation_range", 1000.0));
  light_template_.set_attenuation_constant(float_param("attenuation_constant", 0.9));
  light_template_.set_attenuation_linear(float_param("attenuation_linear", 0.01));
  light_template_.set_attenuation_quadratic(float_param("attenuation_quadratic", 0.001));
  light_template_.set_cast_shadows(node.declare_parameter<bool>("cast_shadows", true));
}

bool GazeboIlluminator::setSite(
  const artemis_mission_interfaces::msg::SiteMetadata & site)
{
  const std::string topic = lightConfigTopic(worldNameForSite(site.site_id));
  if (topic.empty()) {
    light_publisher_ = gz::transport::Node::Publisher();
    return false;
  }

  light_publisher_ = gz_node_.Advertise<gz::msgs::Light>(topic);
  if (!light_publisher_) {
    RCLCPP_ERROR(logger_, "Could not advertise %s.", topic.c_str());
    return false;
  }

  RCLCPP_INFO(logger_, "Light topic: %s", topic.c_str());
  return true;
}

bool GazeboIlluminator::updateSun(
  const artemis_mission_interfaces::msg::SkyObject & sun)
{
  if (!light_publisher_) {
    return false;
  }
  return light_publisher_.Publish(
    withSunDirection(light_template_, sun.direction_enu));
}

}  // namespace gazebo
}  // namespace lunar_illuminator
