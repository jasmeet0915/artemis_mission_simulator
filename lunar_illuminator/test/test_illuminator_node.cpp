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
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "artemis_mission_interfaces/msg/site_metadata.hpp"
#include "artemis_mission_interfaces/msg/sky_object.hpp"
#include "gtest/gtest.h"
#include "lunar_illuminator/illuminator_node.hpp"
#include "lunar_illuminator/simulator_illuminator.hpp"
#include "rclcpp/rclcpp.hpp"

using artemis_mission_interfaces::msg::SiteMetadata;
using artemis_mission_interfaces::msg::SkyObject;
using lunar_illuminator::IlluminatorNode;
using lunar_illuminator::SimulatorIlluminator;
using namespace std::chrono_literals;

namespace
{

/// Records what the node forwards; setSite's result is under test control.
class FakeIlluminator : public SimulatorIlluminator
{
public:
  bool setSite(const SiteMetadata & site) override
  {
    site_ids.push_back(site.site_id);
    return site_result;
  }

  bool updateSun(const SkyObject & sun) override
  {
    suns.push_back(sun);
    return true;
  }

  std::vector<std::string> site_ids;
  std::vector<SkyObject> suns;
  bool site_result{true};
};

SiteMetadata site(const std::string & site_id)
{
  SiteMetadata msg;
  msg.site_id = site_id;
  msg.display_name = site_id;
  return msg;
}

SkyObject sun(double x, double y, double z, double elevation_deg = 10.0)
{
  SkyObject msg;
  msg.name = "sun";
  msg.direction_enu.x = x;
  msg.direction_enu.y = y;
  msg.direction_enu.z = z;
  msg.elevation_deg = elevation_deg;
  return msg;
}

class IlluminatorNodeTest : public ::testing::Test
{
protected:
  static void SetUpTestSuite() {rclcpp::init(0, nullptr);}
  static void TearDownTestSuite() {rclcpp::shutdown();}

  void SetUp() override
  {
    // Per-test topics: other packages' tests publish on the real Sun topic
    // during colcon test, and one test's latched site must not leak into the
    // next.
    const std::string prefix = std::string("/illuminator_test/") +
      ::testing::UnitTest::GetInstance()->current_test_info()->name();
    site_topic_ = prefix + "/site";
    sun_topic_ = prefix + "/sun";

    helper_ = std::make_shared<rclcpp::Node>("illuminator_test_helper");
    site_pub_ = helper_->create_publisher<SiteMetadata>(
      site_topic_, rclcpp::QoS(1).transient_local());
    sun_pub_ = helper_->create_publisher<SkyObject>(sun_topic_, 10);
    executor_.add_node(helper_);
  }

  void startNode()
  {
    auto fake = std::make_unique<FakeIlluminator>();
    fake_ = fake.get();

    rclcpp::NodeOptions options;
    options.parameter_overrides(
      {{"site_metadata_topic", site_topic_}, {"sun_topic", sun_topic_}});
    node_ = std::make_shared<IlluminatorNode>(
      [&fake](rclcpp::Node &) {return std::move(fake);}, options);
    executor_.add_node(node_);

    ASSERT_TRUE(
      spinUntil(
        [this] {
          return site_pub_->get_subscription_count() > 0 &&
                 sun_pub_->get_subscription_count() > 0;
        }));
  }

  bool spinUntil(
    const std::function<bool()> & done, std::chrono::milliseconds timeout = 3000ms)
  {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
      executor_.spin_some(10ms);
      if (done()) {
        return true;
      }
      std::this_thread::sleep_for(5ms);
    }
    return done();
  }

  /// For "nothing should arrive" checks.
  void spinFor(std::chrono::milliseconds duration)
  {
    spinUntil([] {return false;}, duration);
  }

  std::string site_topic_;
  std::string sun_topic_;
  rclcpp::executors::SingleThreadedExecutor executor_;
  rclcpp::Node::SharedPtr helper_;
  rclcpp::Publisher<SiteMetadata>::SharedPtr site_pub_;
  rclcpp::Publisher<SkyObject>::SharedPtr sun_pub_;
  std::shared_ptr<IlluminatorNode> node_;
  FakeIlluminator * fake_{nullptr};
};

}  // namespace

TEST_F(IlluminatorNodeTest, SunBeforeSiteIsDropped)
{
  startNode();
  sun_pub_->publish(sun(0.0, 0.0, 1.0));
  spinFor(300ms);
  EXPECT_TRUE(fake_->suns.empty());
}

TEST_F(IlluminatorNodeTest, SiteThenSunReachesTheSimulator)
{
  startNode();
  site_pub_->publish(site("shackleton_rim"));
  ASSERT_TRUE(spinUntil([this] {return fake_->site_ids.size() == 1;}));

  // Below the horizon on purpose: night is the scene's business, not ours.
  sun_pub_->publish(sun(0.1, 0.2, 0.9, -3.0));
  ASSERT_TRUE(spinUntil([this] {return fake_->suns.size() == 1;}));

  EXPECT_EQ(fake_->site_ids, std::vector<std::string>{"shackleton_rim"});
  EXPECT_DOUBLE_EQ(fake_->suns[0].direction_enu.z, 0.9);
}

TEST_F(IlluminatorNodeTest, RepeatedSiteIsIgnored)
{
  startNode();
  site_pub_->publish(site("shackleton_rim"));
  ASSERT_TRUE(spinUntil([this] {return fake_->site_ids.size() == 1;}));
  site_pub_->publish(site("shackleton_rim"));
  spinFor(300ms);
  EXPECT_EQ(fake_->site_ids.size(), 1u);
}

TEST_F(IlluminatorNodeTest, LatchedSiteReachesALateStartingNode)
{
  // The mission manager latches site metadata; an illuminator that starts
  // after it published must still learn the site.
  site_pub_->publish(site("shackleton_rim"));
  spinFor(100ms);
  startNode();
  ASSERT_TRUE(spinUntil([this] {return fake_->site_ids.size() == 1;}));
  EXPECT_EQ(fake_->site_ids, std::vector<std::string>{"shackleton_rim"});
}

TEST_F(IlluminatorNodeTest, EmptySiteIdIsRejected)
{
  startNode();
  site_pub_->publish(site(""));
  spinFor(300ms);
  sun_pub_->publish(sun(0.0, 0.0, 1.0));
  spinFor(300ms);
  EXPECT_TRUE(fake_->site_ids.empty());
  EXPECT_TRUE(fake_->suns.empty());
}

TEST_F(IlluminatorNodeTest, FailedSiteDropsSunAndSameSiteRetries)
{
  startNode();
  fake_->site_result = false;
  site_pub_->publish(site("shackleton_rim"));
  ASSERT_TRUE(spinUntil([this] {return fake_->site_ids.size() == 1;}));
  sun_pub_->publish(sun(0.0, 0.0, 1.0));
  spinFor(300ms);
  EXPECT_TRUE(fake_->suns.empty());

  fake_->site_result = true;
  site_pub_->publish(site("shackleton_rim"));
  ASSERT_TRUE(spinUntil([this] {return fake_->site_ids.size() == 2;}));
  sun_pub_->publish(sun(0.0, 0.0, 1.0));
  ASSERT_TRUE(spinUntil([this] {return fake_->suns.size() == 1;}));
}

TEST_F(IlluminatorNodeTest, SiteChangeSetsTheNewSite)
{
  startNode();
  site_pub_->publish(site("shackleton_rim"));
  ASSERT_TRUE(spinUntil([this] {return fake_->site_ids.size() == 1;}));
  site_pub_->publish(site("de_gerlache_rim"));
  ASSERT_TRUE(spinUntil([this] {return fake_->site_ids.size() == 2;}));
  EXPECT_EQ(
    fake_->site_ids,
    (std::vector<std::string>{"shackleton_rim", "de_gerlache_rim"}));
}
