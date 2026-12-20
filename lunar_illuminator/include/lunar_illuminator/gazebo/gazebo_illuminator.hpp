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

#ifndef LUNAR_ILLUMINATOR__GAZEBO__GAZEBO_ILLUMINATOR_HPP_
#define LUNAR_ILLUMINATOR__GAZEBO__GAZEBO_ILLUMINATOR_HPP_

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>

#include "gz/msgs/light.pb.h"
#include "gz/transport/Node.hh"
#include "lunar_illuminator/simulator_illuminator.hpp"
#include "rclcpp/rclcpp.hpp"

namespace lunar_illuminator
{
namespace gazebo
{

/// Drives a Gazebo world's directional sun over gz-transport from its own loop.
/**
 * A thread wakes at update_rate_hz, reads the latest site and Sun from the
 * base, advertises the site's world light_config topic when the site changes
 * and publishes the light. An unchanged light is republished every pass on
 * purpose: it restores the light after a dropped message or a Gazebo restart.
 */
class GazeboIlluminator : public SimulatorIlluminator
{
public:
  /// Declares the light parameters and update_rate_hz, then starts the loop.
  /// Takes only what it needs from the node: it cannot create ROS entities.
  GazeboIlluminator(
    const rclcpp::node_interfaces::NodeParametersInterface::SharedPtr & parameters,
    const rclcpp::node_interfaces::NodeLoggingInterface::SharedPtr & logging);

  /// Stops and joins the loop.
  ~GazeboIlluminator() override;

  /// The complete light spec sent on every update; only the direction changes.
  const gz::msgs::Light & sunLightTemplate() const {return sun_light_template_;}

private:
  /// Applies the latest mission site and sun to the Gazebo world each period.
  void illuminationLoop();

  const rclcpp::Logger logger_;
  const gz::msgs::Light sun_light_template_;
  const std::chrono::nanoseconds sun_update_period_;
  // Throttles loop warnings; steady so a paused sim clock cannot mute them.
  rclcpp::Clock loop_warn_clock_{RCL_STEADY_TIME};

  // Touched only by the illumination thread.
  gz::transport::Node gz_transport_node_;
  gz::transport::Node::Publisher sun_light_publisher_;
  std::string current_site_id_;

  std::mutex loop_stop_mutex_;
  std::condition_variable loop_stop_cv_;
  bool loop_stop_{false};
  // Declared last so it starts only once every member above exists.
  std::thread illumination_thread_;
};

}  // namespace gazebo
}  // namespace lunar_illuminator

#endif  // LUNAR_ILLUMINATOR__GAZEBO__GAZEBO_ILLUMINATOR_HPP_
