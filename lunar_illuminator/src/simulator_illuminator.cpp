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

#include "lunar_illuminator/simulator_illuminator.hpp"

#include <mutex>
#include <optional>

namespace lunar_illuminator
{

void SimulatorIlluminator::setMissionSite(
  const artemis_mission_interfaces::msg::SiteMetadata & site)
{
  const std::lock_guard<std::mutex> lock(state_mutex_);
  if (!mission_site_ || mission_site_->site_id != site.site_id) {
    sim_sun_.reset();
  }
  mission_site_ = site;
}

void SimulatorIlluminator::updateSimSun(
  const artemis_mission_interfaces::msg::SkyObject & sun)
{
  const std::lock_guard<std::mutex> lock(state_mutex_);
  sim_sun_ = sun;
}

std::optional<artemis_mission_interfaces::msg::SiteMetadata>
SimulatorIlluminator::missionSite() const
{
  const std::lock_guard<std::mutex> lock(state_mutex_);
  return mission_site_;
}

std::optional<artemis_mission_interfaces::msg::SkyObject>
SimulatorIlluminator::simSun() const
{
  const std::lock_guard<std::mutex> lock(state_mutex_);
  return sim_sun_;
}

}  // namespace lunar_illuminator
