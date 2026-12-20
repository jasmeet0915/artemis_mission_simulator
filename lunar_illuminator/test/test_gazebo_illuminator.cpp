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

#include <memory>
#include <vector>

#include "artemis_mission_interfaces/msg/site_metadata.hpp"
#include "artemis_mission_interfaces/msg/sky_object.hpp"
#include "gtest/gtest.h"
#include "lunar_illuminator/gazebo/gazebo_illuminator.hpp"
#include "rclcpp/rclcpp.hpp"

using lunar_illuminator::gazebo::GazeboIlluminator;

namespace
{

class GazeboIlluminatorTest : public ::testing::Test
{
protected:
  static void SetUpTestSuite() {rclcpp::init(0, nullptr);}
  static void TearDownTestSuite() {rclcpp::shutdown();}

  static std::shared_ptr<rclcpp::Node> makeNode(
    const std::vector<rclcpp::Parameter> & overrides = {})
  {
    rclcpp::NodeOptions options;
    options.parameter_overrides(overrides);
    return std::make_shared<rclcpp::Node>("gazebo_illuminator_test", options);
  }
};

}  // namespace

// A start with no parameters must not black the sun out: gz.msgs.Light's wire
// default for intensity is 0, so the default has to come from us.
TEST_F(GazeboIlluminatorTest, DefaultsMatchTheSdfSun)
{
  auto node = makeNode();
  const GazeboIlluminator illuminator{*node};
  const auto & light = illuminator.lightTemplate();

  EXPECT_EQ(light.name(), "sun");
  EXPECT_EQ(light.type(), gz::msgs::Light::DIRECTIONAL);
  EXPECT_FLOAT_EQ(light.intensity(), 1.0f);

  EXPECT_FLOAT_EQ(light.diffuse().r(), 0.8f);
  EXPECT_FLOAT_EQ(light.diffuse().g(), 0.8f);
  EXPECT_FLOAT_EQ(light.diffuse().b(), 0.8f);
  EXPECT_FLOAT_EQ(light.diffuse().a(), 1.0f);

  EXPECT_FLOAT_EQ(light.specular().r(), 0.2f);
  EXPECT_FLOAT_EQ(light.specular().g(), 0.2f);
  EXPECT_FLOAT_EQ(light.specular().b(), 0.2f);
  EXPECT_FLOAT_EQ(light.specular().a(), 1.0f);

  EXPECT_FLOAT_EQ(light.range(), 1000.0f);
  EXPECT_FLOAT_EQ(light.attenuation_constant(), 0.9f);
  EXPECT_FLOAT_EQ(light.attenuation_linear(), 0.01f);
  EXPECT_FLOAT_EQ(light.attenuation_quadratic(), 0.001f);
  EXPECT_TRUE(light.cast_shadows());
}

TEST_F(GazeboIlluminatorTest, ParameterOverridesReachTheTemplate)
{
  auto node = makeNode(
    {rclcpp::Parameter("intensity", 0.5),
      rclcpp::Parameter("diffuse", std::vector<double>{1.0, 0.5, 0.25})});
  const GazeboIlluminator illuminator{*node};
  const auto & light = illuminator.lightTemplate();

  EXPECT_FLOAT_EQ(light.intensity(), 0.5f);
  EXPECT_FLOAT_EQ(light.diffuse().r(), 1.0f);
  EXPECT_FLOAT_EQ(light.diffuse().g(), 0.5f);
  EXPECT_FLOAT_EQ(light.diffuse().b(), 0.25f);
  // Only RGB given: alpha defaults to opaque.
  EXPECT_FLOAT_EQ(light.diffuse().a(), 1.0f);
}

TEST_F(GazeboIlluminatorTest, UpdateSunBeforeSetSiteFails)
{
  auto node = makeNode();
  GazeboIlluminator illuminator{*node};
  artemis_mission_interfaces::msg::SkyObject sun;
  sun.direction_enu.z = 1.0;
  EXPECT_FALSE(illuminator.updateSun(sun));
}

TEST_F(GazeboIlluminatorTest, SetSiteSucceedsForANamedSite)
{
  auto node = makeNode();
  GazeboIlluminator illuminator{*node};
  artemis_mission_interfaces::msg::SiteMetadata site;
  site.site_id = "shackleton_rim";
  EXPECT_TRUE(illuminator.setSite(site));
}
