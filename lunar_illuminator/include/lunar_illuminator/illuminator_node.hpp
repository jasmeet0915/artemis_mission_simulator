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

#ifndef LUNAR_ILLUMINATOR__ILLUMINATOR_NODE_HPP_
#define LUNAR_ILLUMINATOR__ILLUMINATOR_NODE_HPP_

#include <functional>
#include <memory>
#include <string>

#include "artemis_mission_interfaces/msg/site_metadata.hpp"
#include "artemis_mission_interfaces/msg/sky_object.hpp"
#include "lunar_illuminator/simulator_illuminator.hpp"
#include "rclcpp/rclcpp.hpp"

namespace lunar_illuminator
{

/// Builds the simulator side from the node's parameters and logging
/// interfaces only: it can declare its own parameters and log, but cannot
/// create ROS entities.
using SimulatorIlluminatorFactory =
  std::function<std::unique_ptr<SimulatorIlluminator>(
      const rclcpp::node_interfaces::NodeParametersInterface::SharedPtr &,
      const rclcpp::node_interfaces::NodeLoggingInterface::SharedPtr &)>;

/// Stores site metadata and the sky tracker's Sun into a SimulatorIlluminator.
/**
 * Simulator-agnostic, and only writes state: the simulator applies it from its
 * own loop. Nothing can be illuminated until site metadata names the site, so
 * Sun messages before that are dropped.
 */
class IlluminatorNode : public rclcpp::Node
{
public:
  explicit IlluminatorNode(
    SimulatorIlluminatorFactory make_illuminator,
    const rclcpp::NodeOptions & options = rclcpp::NodeOptions());

private:
  void onMissionSiteMetadata(const artemis_mission_interfaces::msg::SiteMetadata & msg);
  void onSkyTrackerSun(const artemis_mission_interfaces::msg::SkyObject & msg);

  std::unique_ptr<SimulatorIlluminator> sim_illuminator_;
  // Current site; empty until site metadata names one.
  std::string mission_site_id_;

  rclcpp::Subscription<artemis_mission_interfaces::msg::SiteMetadata>::SharedPtr
    mission_site_subscription_;
  rclcpp::Subscription<artemis_mission_interfaces::msg::SkyObject>::SharedPtr
    sky_tracker_sun_subscription_;
};

}  // namespace lunar_illuminator

#endif  // LUNAR_ILLUMINATOR__ILLUMINATOR_NODE_HPP_
