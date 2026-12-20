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

#include <mutex>
#include <optional>

#include "artemis_mission_interfaces/msg/site_metadata.hpp"
#include "artemis_mission_interfaces/msg/sky_object.hpp"

namespace lunar_illuminator
{

/// Holds the latest site and Sun for a simulator to apply at its own pace.
/**
 * IlluminatorNode writes through the setters as ROS messages arrive; a derived
 * simulator class reads copies through missionSite() and simSun() from its own update
 * loop. ROS message arrival never drives the simulator directly.
 *
 * Thread-safe: the setters and getters may be called from different threads.
 */
class SimulatorIlluminator
{
public:
  virtual ~SimulatorIlluminator() = default;

  SimulatorIlluminator(const SimulatorIlluminator &) = delete;
  SimulatorIlluminator & operator=(const SimulatorIlluminator &) = delete;

  /// Store the site. A different site_id clears the held Sun, which was
  /// computed for the old site; the same site re-delivered keeps it.
  void setMissionSite(const artemis_mission_interfaces::msg::SiteMetadata & site);

  /// Store the latest Sun.
  void updateSimSun(const artemis_mission_interfaces::msg::SkyObject & sun);

protected:
  SimulatorIlluminator() = default;

  /// Copy of the latest site, if any.
  std::optional<artemis_mission_interfaces::msg::SiteMetadata> missionSite() const;

  /// Copy of the latest Sun for the current site, if any.
  std::optional<artemis_mission_interfaces::msg::SkyObject> simSun() const;

private:
  mutable std::mutex state_mutex_;
  std::optional<artemis_mission_interfaces::msg::SiteMetadata> mission_site_;
  std::optional<artemis_mission_interfaces::msg::SkyObject> sim_sun_;
};

}  // namespace lunar_illuminator

#endif  // LUNAR_ILLUMINATOR__SIMULATOR_ILLUMINATOR_HPP_
