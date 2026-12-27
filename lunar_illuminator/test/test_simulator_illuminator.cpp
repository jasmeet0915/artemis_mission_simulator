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

#include <string>

#include "artemis_mission_interfaces/msg/site_metadata.hpp"
#include "artemis_mission_interfaces/msg/sky_object.hpp"
#include "gtest/gtest.h"
#include "lunar_illuminator/simulator_illuminator.hpp"

using artemis_mission_interfaces::msg::SiteMetadata;
using artemis_mission_interfaces::msg::SkyObject;
using lunar_illuminator::SimulatorIlluminator;

namespace
{

/// Exposes the protected state the way a simulator's loop would read it.
class StateProbe : public SimulatorIlluminator
{
public:
  using SimulatorIlluminator::missionSite;
  using SimulatorIlluminator::simSun;
};

SiteMetadata site(const std::string & site_id)
{
  SiteMetadata msg;
  msg.site_id = site_id;
  return msg;
}

SkyObject sun(double z)
{
  SkyObject msg;
  msg.direction_enu.z = z;
  return msg;
}

}  // namespace

TEST(SimulatorIlluminator, StartsEmpty)
{
  const StateProbe probe;
  EXPECT_FALSE(probe.missionSite().has_value());
  EXPECT_FALSE(probe.simSun().has_value());
}

TEST(SimulatorIlluminator, HoldsTheLatestSiteAndSun)
{
  StateProbe probe;
  probe.setMissionSite(site("shackleton_rim"));
  probe.updateSimSun(sun(0.5));
  probe.updateSimSun(sun(0.9));

  ASSERT_TRUE(probe.missionSite().has_value());
  EXPECT_EQ(probe.missionSite()->site_id, "shackleton_rim");
  ASSERT_TRUE(probe.simSun().has_value());
  EXPECT_DOUBLE_EQ(probe.simSun()->direction_enu.z, 0.9);
}

TEST(SimulatorIlluminator, SiteChangeClearsTheSun)
{
  // The held Sun was computed for the old site; it must not light the new one.
  StateProbe probe;
  probe.setMissionSite(site("shackleton_rim"));
  probe.updateSimSun(sun(0.9));
  probe.setMissionSite(site("de_gerlache_rim"));

  EXPECT_EQ(probe.missionSite()->site_id, "de_gerlache_rim");
  EXPECT_FALSE(probe.simSun().has_value());
}

TEST(SimulatorIlluminator, SameSiteKeepsTheSun)
{
  // Latched site metadata is re-delivered; that must not blank the light.
  StateProbe probe;
  probe.setMissionSite(site("shackleton_rim"));
  probe.updateSimSun(sun(0.9));
  probe.setMissionSite(site("shackleton_rim"));

  ASSERT_TRUE(probe.simSun().has_value());
  EXPECT_DOUBLE_EQ(probe.simSun()->direction_enu.z, 0.9);
}
