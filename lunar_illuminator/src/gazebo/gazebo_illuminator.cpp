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

#include <chrono>
#include <mutex>
#include <stdexcept>
#include <string>
#include <vector>

#include "lunar_illuminator/gazebo/gz_light.hpp"

namespace lunar_illuminator
{
namespace gazebo
{

namespace
{
constexpr int kWarnThrottleMs = 5000;

using ParametersInterface = rclcpp::node_interfaces::NodeParametersInterface;
using LoggingInterface = rclcpp::node_interfaces::NodeLoggingInterface;

gz::msgs::Color colorFromRgba(const std::vector<double> & rgba)
{
  // Alpha defaults to opaque if the parameter gives only RGB.
  gz::msgs::Color color;
  color.set_r(rgba.size() > 0 ? static_cast<float>(rgba[0]) : 0.0f);
  color.set_g(rgba.size() > 1 ? static_cast<float>(rgba[1]) : 0.0f);
  color.set_b(rgba.size() > 2 ? static_cast<float>(rgba[2]) : 0.0f);
  color.set_a(rgba.size() > 3 ? static_cast<float>(rgba[3]) : 1.0f);
  return color;
}

gz::msgs::Light sunLightFromParameters(ParametersInterface & parameters)
{
  // gz.msgs.Light zeroes every field it is not given, and Gazebo replaces the
  // light wholesale, so every field the sun needs is set here. The parameter
  // defaults mirror <light name="sun"> in the world SDFs (intensity 1.0 is
  // SDFormat's default; leaving it unset would black the sun out).
  // gz.msgs.Light stores the scalars as float; ROS parameters are double.
  using rclcpp::ParameterValue;

  gz::msgs::Light light;
  light.set_name(
    parameters.declare_parameter("light_name", ParameterValue("sun")).get<std::string>());
  light.set_type(gz::msgs::Light::DIRECTIONAL);
  light.set_intensity(
    static_cast<float>(
      parameters.declare_parameter("intensity", ParameterValue(1.0)).get<double>()));
  *light.mutable_diffuse() = colorFromRgba(
    parameters.declare_parameter(
      "diffuse", ParameterValue(std::vector<double>{0.8, 0.8, 0.8, 1.0}))
    .get<std::vector<double>>());
  *light.mutable_specular() = colorFromRgba(
    parameters.declare_parameter(
      "specular", ParameterValue(std::vector<double>{0.2, 0.2, 0.2, 1.0}))
    .get<std::vector<double>>());
  light.set_range(
    static_cast<float>(
      parameters.declare_parameter("attenuation_range", ParameterValue(1000.0)).get<double>()));
  light.set_attenuation_constant(
    static_cast<float>(
      parameters.declare_parameter("attenuation_constant", ParameterValue(0.9)).get<double>()));
  light.set_attenuation_linear(
    static_cast<float>(
      parameters.declare_parameter("attenuation_linear", ParameterValue(0.01)).get<double>()));
  light.set_attenuation_quadratic(
    static_cast<float>(
      parameters.declare_parameter("attenuation_quadratic", ParameterValue(0.001))
      .get<double>()));
  light.set_cast_shadows(
    parameters.declare_parameter("cast_shadows", ParameterValue(true)).get<bool>());
  return light;
}

std::chrono::nanoseconds sunUpdatePeriodFromParameters(ParametersInterface & parameters)
{
  const double rate_hz = parameters.declare_parameter(
    "update_rate_hz", rclcpp::ParameterValue(10.0)).get<double>();
  if (rate_hz <= 0.0) {
    throw std::invalid_argument("update_rate_hz must be > 0.");
  }
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
    std::chrono::duration<double>(1.0 / rate_hz));
}
}  // namespace

GazeboIlluminator::GazeboIlluminator(
  const ParametersInterface::SharedPtr & parameters,
  const LoggingInterface::SharedPtr & logging)
: logger_(logging->get_logger()),
  sun_light_template_(sunLightFromParameters(*parameters)),
  sun_update_period_(sunUpdatePeriodFromParameters(*parameters)),
  illumination_thread_([this] {illuminationLoop();})
{
}

GazeboIlluminator::~GazeboIlluminator()
{
  {
    const std::lock_guard<std::mutex> lock(loop_stop_mutex_);
    loop_stop_ = true;
  }
  loop_stop_cv_.notify_all();
  illumination_thread_.join();
}

void GazeboIlluminator::illuminationLoop()
{
  std::unique_lock<std::mutex> stop_lock(loop_stop_mutex_);
  while (!loop_stop_) {
    stop_lock.unlock();

    const auto mission_site = missionSite();
    if (mission_site && mission_site->site_id != current_site_id_) {
      const std::string topic =
        lightConfigTopic(gazeboWorldNameForSite(mission_site->site_id));
      sun_light_publisher_ = gz_transport_node_.Advertise<gz::msgs::Light>(topic);
      if (sun_light_publisher_) {
        current_site_id_ = mission_site->site_id;
        RCLCPP_INFO(logger_, "Light topic: %s", topic.c_str());
      } else {
        // Not remembered, so the next pass tries again.
        current_site_id_.clear();
        RCLCPP_ERROR_THROTTLE(
          logger_, loop_warn_clock_, kWarnThrottleMs,
          "Could not advertise '%s'; retrying.", topic.c_str());
      }
    }

    // Republished every pass even when unchanged: restores the light after a
    // dropped message or a Gazebo restart.
    const auto sim_sun = simSun();
    if (mission_site && sim_sun && sun_light_publisher_ &&
      !sun_light_publisher_.Publish(
        orientSunLight(
          sun_light_template_,
          enuToTerrainGrid(sim_sun->direction_enu, mission_site->origin_longitude))))
    {
      RCLCPP_WARN_THROTTLE(
        logger_, loop_warn_clock_, kWarnThrottleMs,
        "Failed to publish the sun light for site '%s'.", current_site_id_.c_str());
    }

    stop_lock.lock();
    // Wakes early on stop, so shutdown never waits out a period.
    loop_stop_cv_.wait_for(stop_lock, sun_update_period_, [this] {return loop_stop_;});
  }
}

}  // namespace gazebo
}  // namespace lunar_illuminator
