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

#include "lunar_illuminator/illuminator_node.hpp"

#include <string>
#include <utility>

namespace lunar_illuminator
{

namespace
{
constexpr int kWarnThrottleMs = 5000;
}  // namespace

IlluminatorNode::IlluminatorNode(
  SimulatorIlluminatorFactory make_illuminator,
  const rclcpp::NodeOptions & options)
: rclcpp::Node("lunar_illuminator", options)
{
  const auto site_metadata_topic = this->declare_parameter<std::string>(
    "site_metadata_topic", "/mission/site_metadata");
  const auto sun_topic = this->declare_parameter<std::string>(
    "sun_topic", "/lunar_sky_tracker/sun");

  illuminator_ = make_illuminator(*this);

  // The mission manager latches site metadata, so match its durability or a
  // late-joining illuminator would never learn the site.
  rclcpp::QoS metadata_qos{1};
  metadata_qos.transient_local();

  site_metadata_subscription_ =
    this->create_subscription<artemis_mission_interfaces::msg::SiteMetadata>(
    site_metadata_topic, metadata_qos,
    [this](const artemis_mission_interfaces::msg::SiteMetadata & msg) {
      this->onSiteMetadata(msg);
    });

  sun_subscription_ =
    this->create_subscription<artemis_mission_interfaces::msg::SkyObject>(
    sun_topic, 10,
    [this](const artemis_mission_interfaces::msg::SkyObject & msg) {
      this->onSkyObject(msg);
    });

  RCLCPP_INFO(
    this->get_logger(),
    "Lunar Illuminator waiting for site metadata on %s.",
    site_metadata_topic.c_str());
}

void IlluminatorNode::onSiteMetadata(
  const artemis_mission_interfaces::msg::SiteMetadata & msg)
{
  // Metadata is latched and may be re-delivered; only act on a real change.
  if (site_ready_ && msg.site_id == site_id_) {
    return;
  }

  if (msg.site_id.empty()) {
    RCLCPP_ERROR(
      this->get_logger(),
      "Site metadata carried an empty site_id; ignoring it.");
    return;
  }

  site_ready_ = illuminator_->setSite(msg);
  if (!site_ready_) {
    // Not remembered, so the same site re-delivered tries again. The node
    // stays alive: the simulator may simply not be up yet.
    site_id_.clear();
    RCLCPP_ERROR(
      this->get_logger(),
      "Simulator could not be set up for site '%s'.", msg.site_id.c_str());
    return;
  }

  site_id_ = msg.site_id;
  RCLCPP_INFO(
    this->get_logger(), "Illuminating '%s'.", msg.display_name.c_str());
}

void IlluminatorNode::onSkyObject(
  const artemis_mission_interfaces::msg::SkyObject & msg)
{
  if (!site_ready_) {
    RCLCPP_WARN_THROTTLE(
      this->get_logger(), *this->get_clock(), kWarnThrottleMs,
      "Dropping sun updates until site metadata names the site.");
    return;
  }

  // Elevation below the horizon is forwarded too: what night looks like is the
  // scene's business, not the illuminator's.
  if (!illuminator_->updateSun(msg)) {
    RCLCPP_WARN_THROTTLE(
      this->get_logger(), *this->get_clock(), kWarnThrottleMs,
      "Simulator failed to apply a sun update.");
  }
}

}  // namespace lunar_illuminator
