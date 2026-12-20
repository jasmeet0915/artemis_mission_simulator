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

#ifndef LUNAR_ILLUMINATOR__SIMULATOR_ILLUMINATOR_HPP_
#define LUNAR_ILLUMINATOR__SIMULATOR_ILLUMINATOR_HPP_

#include "artemis_mission_interfaces/msg/site_metadata.hpp"
#include "artemis_mission_interfaces/msg/sky_object.hpp"

namespace lunar_illuminator
{

/// What a simulator implements to have its sun driven by the illuminator.
/**
 * IlluminatorNode owns the ROS side (subscriptions, QoS, ordering) and calls
 * these. Everything about how the simulator names its world, which way its
 * light vector points or how its terrain is placed belongs in the
 * implementation.
 */
class SimulatorIlluminator
{
public:
  virtual ~SimulatorIlluminator() = default;

  /// Prepare the simulator for this site. False: not ready, Sun updates are
  /// dropped until a later site message succeeds.
  virtual bool setSite(
    const artemis_mission_interfaces::msg::SiteMetadata & site) = 0;

  /// Apply one Sun update. False: the update could not be applied.
  virtual bool updateSun(
    const artemis_mission_interfaces::msg::SkyObject & sun) = 0;
};

}  // namespace lunar_illuminator

#endif  // LUNAR_ILLUMINATOR__SIMULATOR_ILLUMINATOR_HPP_
