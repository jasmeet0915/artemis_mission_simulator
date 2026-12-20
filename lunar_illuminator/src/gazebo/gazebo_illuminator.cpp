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

template<typename T>
T declare(ParametersInterface & parameters, const std::string & name, const T & fallback)
{
  return parameters.declare_parameter(name, rclcpp::ParameterValue(fallback)).get<T>();
}

gz::msgs::Light lightFromParameters(ParametersInterface & parameters)
{
  // gz.msgs.Light zeroes every field it is not given, and Gazebo replaces the
  // light wholesale, so every field the sun needs is set here. The parameter
  // defaults mirror <light name="sun"> in the world SDFs (intensity 1.0 is
  // SDFormat's default; leaving it unset would black the sun out).

  // gz.msgs.Light stores these as float; ROS parameters are double.
  const auto float_param = [&parameters](const std::string & name, double fallback) {
      return static_cast<float>(declare(parameters, name, fallback));
    };

  gz::msgs::Light light;
  light.set_name(declare<std::string>(parameters, "light_name", "sun"));
  light.set_type(gz::msgs::Light::DIRECTIONAL);
  light.set_intensity(float_param("intensity", 1.0));
  *light.mutable_diffuse() = toColor(
    declare(parameters, "diffuse", std::vector<double>{0.8, 0.8, 0.8, 1.0}));
  *light.mutable_specular() = toColor(
    declare(parameters, "specular", std::vector<double>{0.2, 0.2, 0.2, 1.0}));
  light.set_range(float_param("attenuation_range", 1000.0));
  light.set_attenuation_constant(float_param("attenuation_constant", 0.9));
  light.set_attenuation_linear(float_param("attenuation_linear", 0.01));
  light.set_attenuation_quadratic(float_param("attenuation_quadratic", 0.001));
  light.set_cast_shadows(declare(parameters, "cast_shadows", true));
  return light;
}

std::chrono::nanoseconds periodFromParameters(ParametersInterface & parameters)
{
  const double rate_hz = declare(parameters, "update_rate_hz", 10.0);
  if (rate_hz <= 0.0) {
    throw std::invalid_argument("update_rate_hz must be > 0.");
  }
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
    std::chrono::duration<double>(1.0 / rate_hz));
}
}  // namespace

GazeboIlluminator::GazeboIlluminator(
  const ParametersInterface::SharedPtr & parameters,
  const rclcpp::Logger & logger)
: logger_(logger),
  light_template_(lightFromParameters(*parameters)),
  update_period_(periodFromParameters(*parameters)),
  loop_thread_([this] {run();})
{
}

GazeboIlluminator::~GazeboIlluminator()
{
  {
    const std::lock_guard<std::mutex> lock(stop_mutex_);
    stop_ = true;
  }
  stop_cv_.notify_all();
  loop_thread_.join();
}

void GazeboIlluminator::run()
{
  std::unique_lock<std::mutex> lock(stop_mutex_);
  while (!stop_) {
    lock.unlock();
    tick();
    lock.lock();
    // Wakes early on stop, so shutdown never waits out a period.
    stop_cv_.wait_for(lock, update_period_, [this] {return stop_;});
  }
}

void GazeboIlluminator::tick()
{
  const auto site = this->site();
  if (!site) {
    return;
  }

  if (site->site_id != advertised_site_id_) {
    const std::string topic = lightConfigTopic(worldNameForSite(site->site_id));
    light_publisher_ = gz_node_.Advertise<gz::msgs::Light>(topic);
    if (!light_publisher_) {
      // Not remembered, so the next tick tries again.
      advertised_site_id_.clear();
      RCLCPP_ERROR_THROTTLE(
        logger_, warn_clock_, kWarnThrottleMs,
        "Could not advertise '%s'; retrying.", topic.c_str());
      return;
    }
    advertised_site_id_ = site->site_id;
    RCLCPP_INFO(logger_, "Light topic: %s", topic.c_str());
  }

  const auto sun = this->sun();
  if (!sun) {
    return;
  }

  if (!light_publisher_.Publish(withSunDirection(light_template_, sun->direction_enu))) {
    RCLCPP_WARN_THROTTLE(
      logger_, warn_clock_, kWarnThrottleMs,
      "Failed to publish a light update for site '%s'.", site->site_id.c_str());
  }
}

}  // namespace gazebo
}  // namespace lunar_illuminator
