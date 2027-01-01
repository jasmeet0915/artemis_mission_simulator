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

#include <cmath>
#include <string>

#include "geometry_msgs/msg/vector3.hpp"
#include "gtest/gtest.h"
#include "lunar_illuminator/gazebo/gz_light.hpp"

using lunar_illuminator::gazebo::enuToTerrainGrid;
using lunar_illuminator::gazebo::lightConfigTopic;
using lunar_illuminator::gazebo::orientSunLight;
using lunar_illuminator::gazebo::gazeboWorldNameForSite;

namespace
{
gz::msgs::Light sunLight()
{
  // Mirrors <light name="sun"> in the world SDFs.
  gz::msgs::Light light;
  light.set_name("sun");
  light.set_type(gz::msgs::Light::DIRECTIONAL);
  light.set_intensity(1.0f);
  light.mutable_diffuse()->set_r(0.8f);
  light.mutable_diffuse()->set_g(0.8f);
  light.mutable_diffuse()->set_b(0.8f);
  light.mutable_diffuse()->set_a(1.0f);
  light.mutable_specular()->set_r(0.2f);
  light.mutable_specular()->set_g(0.2f);
  light.mutable_specular()->set_b(0.2f);
  light.mutable_specular()->set_a(1.0f);
  light.set_range(1000.0f);
  light.set_attenuation_constant(0.9f);
  light.set_attenuation_linear(0.01f);
  light.set_attenuation_quadratic(0.001f);
  light.set_cast_shadows(true);
  return light;
}

geometry_msgs::msg::Vector3 vec(double x, double y, double z)
{
  geometry_msgs::msg::Vector3 v;
  v.x = x;
  v.y = y;
  v.z = z;
  return v;
}
}  // namespace

TEST(GazeboWorldNameForSite, AppendsWorldSuffix)
{
  EXPECT_EQ(gazeboWorldNameForSite("shackleton_rim"), "shackleton_rim_world");
}

TEST(GazeboWorldNameForSite, EmptySiteIdYieldsEmptyString)
{
  // Callers must never build a topic against a half-formed world name.
  EXPECT_EQ(gazeboWorldNameForSite(""), "");
}

TEST(EnuToTerrainGrid, PrimeMeridianSiteIsUnchanged)
{
  const auto grid = enuToTerrainGrid(vec(0.1, 0.2, 0.9), 0.0);
  EXPECT_DOUBLE_EQ(grid.x, 0.1);
  EXPECT_DOUBLE_EQ(grid.y, 0.2);
  EXPECT_DOUBLE_EQ(grid.z, 0.9);
}

// In the DEM grid a site at longitude lon sits at (sin lon, cos lon) from the
// pole, so North (away from the pole) is that vector and East is 90 deg
// clockwise from it.
TEST(EnuToTerrainGrid, EastAndNorthFollowTheSiteLongitude)
{
  const auto north = enuToTerrainGrid(vec(0.0, 1.0, 0.0), 90.0);
  EXPECT_NEAR(north.x, 1.0, 1e-12);
  EXPECT_NEAR(north.y, 0.0, 1e-12);

  const auto east = enuToTerrainGrid(vec(1.0, 0.0, 0.0), 90.0);
  EXPECT_NEAR(east.x, 0.0, 1e-12);
  EXPECT_NEAR(east.y, -1.0, 1e-12);

  const auto north_west_site = enuToTerrainGrid(vec(0.0, 1.0, 0.0), -30.0);
  EXPECT_NEAR(north_west_site.x, -0.5, 1e-12);
  EXPECT_NEAR(north_west_site.y, std::sqrt(3.0) / 2.0, 1e-12);
}

// Any tilt would shift the Sun's elevation, which at the poles is only a
// degree or two to begin with.
TEST(EnuToTerrainGrid, KeepsTheSunElevation)
{
  const auto grid = enuToTerrainGrid(vec(0.6, 0.8, 0.02), -171.87);
  EXPECT_DOUBLE_EQ(grid.z, 0.02);
  EXPECT_NEAR(std::hypot(grid.x, grid.y), 1.0, 1e-12);
}

TEST(OrientSunLight, LightTravelsAwayFromTheSun)
{
  // gz.msgs.Light's direction is where the light travels: from the Sun into
  // the scene, so the negated Sun vector.
  const auto msg = orientSunLight(sunLight(), vec(0.1, 0.2, 0.9));
  EXPECT_DOUBLE_EQ(msg.direction().x(), -0.1);
  EXPECT_DOUBLE_EQ(msg.direction().y(), -0.2);
  EXPECT_DOUBLE_EQ(msg.direction().z(), -0.9);
}

TEST(OrientSunLight, SunOverheadShinesStraightDown)
{
  const auto msg = orientSunLight(sunLight(), vec(0.0, 0.0, 1.0));
  EXPECT_DOUBLE_EQ(msg.direction().x(), 0.0);
  EXPECT_DOUBLE_EQ(msg.direction().y(), 0.0);
  EXPECT_DOUBLE_EQ(msg.direction().z(), -1.0);
}

// The one that matters: Gazebo replaces rather than merges the light, so a
// message missing the template's fields (intensity above all, whose wire
// default of 0 blacks the sun out) must never go out.
TEST(OrientSunLight, ChangesOnlyTheDirectionOfTheTemplate)
{
  const auto light_template = sunLight();
  // No zero components: -0.0 is an explicitly set proto field, so it would
  // make the text dumps differ while the values are equal.
  const auto msg = orientSunLight(light_template, vec(0.1, 0.2, 0.9));

  gz::msgs::Light expected = light_template;
  expected.mutable_direction()->set_x(-0.1);
  expected.mutable_direction()->set_y(-0.2);
  expected.mutable_direction()->set_z(-0.9);
  EXPECT_EQ(msg.DebugString(), expected.DebugString());
  EXPECT_FLOAT_EQ(msg.intensity(), 1.0f);
  EXPECT_EQ(msg.name(), "sun");
  EXPECT_EQ(msg.type(), gz::msgs::Light::DIRECTIONAL);
}

TEST(LightConfigTopic, IsScopedToTheWorld)
{
  EXPECT_EQ(
    lightConfigTopic("empty_lunar_world"),
    "/world/empty_lunar_world/light_config");
}

TEST(LightConfigTopic, EmptyWorldNameYieldsEmptyString)
{
  // Otherwise we would advertise "/world//light_config".
  EXPECT_EQ(lightConfigTopic(""), "");
}
