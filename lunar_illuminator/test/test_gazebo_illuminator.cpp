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

#include <chrono>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

#include "artemis_mission_interfaces/msg/site_metadata.hpp"
#include "artemis_mission_interfaces/msg/sky_object.hpp"
#include "gtest/gtest.h"
#include "gz/msgs/light.pb.h"
#include "gz/transport/Node.hh"
#include "lunar_illuminator/gazebo/gazebo_illuminator.hpp"
#include "rclcpp/rclcpp.hpp"

using lunar_illuminator::gazebo::GazeboIlluminator;
using namespace std::chrono_literals;

namespace
{

// Never a real world: a Gazebo running during colcon test must not see this.
constexpr char kTestSiteId[] = "illuminator_test_site";
constexpr char kTestTopic[] = "/world/illuminator_test_site_world/light_config";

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

  static std::unique_ptr<GazeboIlluminator> makeIlluminator(rclcpp::Node & node)
  {
    return std::make_unique<GazeboIlluminator>(
      node.get_node_parameters_interface(), node.get_node_logging_interface());
  }
};

/// Collects light_config messages over gz-transport, as Gazebo would.
class LightListener
{
public:
  LightListener()
  {
    node_.Subscribe(kTestTopic, &LightListener::onLight, this);
  }

  std::optional<gz::msgs::Light> waitForLight(std::chrono::milliseconds timeout)
  {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
      {
        const std::lock_guard<std::mutex> lock(state_mutex_);
        if (last_) {
          return last_;
        }
      }
      std::this_thread::sleep_for(10ms);
    }
    return std::nullopt;
  }

private:
  void onLight(const gz::msgs::Light & msg)
  {
    const std::lock_guard<std::mutex> lock(state_mutex_);
    last_ = msg;
  }

  gz::transport::Node node_;
  std::mutex state_mutex_;
  std::optional<gz::msgs::Light> last_;
};

artemis_mission_interfaces::msg::SiteMetadata testSite()
{
  artemis_mission_interfaces::msg::SiteMetadata site;
  site.site_id = kTestSiteId;
  return site;
}

}  // namespace

// A start with no parameters must not black the sun out: gz.msgs.Light's wire
// default for intensity is 0, so the default has to come from us.
TEST_F(GazeboIlluminatorTest, DefaultsMatchTheSdfSun)
{
  auto node = makeNode();
  const auto illuminator = makeIlluminator(*node);
  const auto & light = illuminator->sunLightTemplate();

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
  const auto illuminator = makeIlluminator(*node);
  const auto & light = illuminator->sunLightTemplate();

  EXPECT_FLOAT_EQ(light.intensity(), 0.5f);
  EXPECT_FLOAT_EQ(light.diffuse().r(), 1.0f);
  EXPECT_FLOAT_EQ(light.diffuse().g(), 0.5f);
  EXPECT_FLOAT_EQ(light.diffuse().b(), 0.25f);
  // Only RGB given: alpha defaults to opaque.
  EXPECT_FLOAT_EQ(light.diffuse().a(), 1.0f);
}

TEST_F(GazeboIlluminatorTest, PublishesTheLightAwayFromTheSun)
{
  auto node = makeNode({rclcpp::Parameter("update_rate_hz", 50.0)});
  LightListener listener;
  const auto illuminator = makeIlluminator(*node);

  illuminator->setMissionSite(testSite());
  artemis_mission_interfaces::msg::SkyObject sun;
  sun.direction_enu.x = 0.1;
  sun.direction_enu.y = 0.2;
  sun.direction_enu.z = 0.9;
  illuminator->updateSimSun(sun);

  const auto light = listener.waitForLight(3000ms);
  ASSERT_TRUE(light.has_value());
  EXPECT_DOUBLE_EQ(light->direction().x(), -0.1);
  EXPECT_DOUBLE_EQ(light->direction().y(), -0.2);
  EXPECT_DOUBLE_EQ(light->direction().z(), -0.9);
  EXPECT_FLOAT_EQ(light->intensity(), 1.0f);
}

TEST_F(GazeboIlluminatorTest, TurnsTheSunIntoTheSiteTerrainAxes)
{
  auto node = makeNode({rclcpp::Parameter("update_rate_hz", 50.0)});
  LightListener listener;
  const auto illuminator = makeIlluminator(*node);

  auto site = testSite();
  site.origin_longitude = 90.0;
  illuminator->setMissionSite(site);
  artemis_mission_interfaces::msg::SkyObject sun;
  sun.direction_enu.x = 0.1;
  sun.direction_enu.y = 0.2;
  sun.direction_enu.z = 0.9;
  illuminator->updateSimSun(sun);

  // At 90 deg East, East is grid -Y and North is grid +X.
  const auto light = listener.waitForLight(3000ms);
  ASSERT_TRUE(light.has_value());
  EXPECT_NEAR(light->direction().x(), -0.2, 1e-12);
  EXPECT_NEAR(light->direction().y(), 0.1, 1e-12);
  EXPECT_NEAR(light->direction().z(), -0.9, 1e-12);
}

TEST_F(GazeboIlluminatorTest, NothingIsPublishedWithoutASun)
{
  auto node = makeNode({rclcpp::Parameter("update_rate_hz", 50.0)});
  LightListener listener;
  const auto illuminator = makeIlluminator(*node);

  illuminator->setMissionSite(testSite());
  EXPECT_FALSE(listener.waitForLight(500ms).has_value());
}
