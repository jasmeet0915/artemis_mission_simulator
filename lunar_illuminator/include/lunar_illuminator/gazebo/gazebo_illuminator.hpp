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

#include "artemis_mission_interfaces/msg/site_metadata.hpp"
#include "artemis_mission_interfaces/msg/sky_object.hpp"
#include "gz/msgs/light.pb.h"
#include "gz/transport/Node.hh"
#include "lunar_illuminator/simulator_illuminator.hpp"
#include "rclcpp/rclcpp.hpp"

namespace lunar_illuminator
{
namespace gazebo
{

/// Drives a Gazebo world's directional sun over gz-transport.
class GazeboIlluminator : public SimulatorIlluminator
{
public:
  /// Declares the light parameters on the node and builds the light template.
  explicit GazeboIlluminator(rclcpp::Node & node);

  /// Advertise on the site's world light_config topic.
  bool setSite(const artemis_mission_interfaces::msg::SiteMetadata & site) override;

  /// Publish the template pointing away from the Sun. False before setSite.
  bool updateSun(const artemis_mission_interfaces::msg::SkyObject & sun) override;

  /// The complete light spec sent on every update.
  const gz::msgs::Light & lightTemplate() const {return light_template_;}

private:
  // Only the direction changes between updates.
  gz::msgs::Light light_template_;
  gz::transport::Node gz_node_;
  // Invalid until setSite advertises successfully.
  gz::transport::Node::Publisher light_publisher_;
  rclcpp::Logger logger_;
};

}  // namespace gazebo
}  // namespace lunar_illuminator

#endif  // LUNAR_ILLUMINATOR__GAZEBO__GAZEBO_ILLUMINATOR_HPP_
