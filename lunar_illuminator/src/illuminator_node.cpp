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

  sim_illuminator_ = make_illuminator(
    this->get_node_parameters_interface(), this->get_node_logging_interface());

  // The mission manager latches site metadata, so match its durability or a
  // late-joining illuminator would never learn the site.
  rclcpp::QoS metadata_qos{1};
  metadata_qos.transient_local();

  mission_site_subscription_ =
    this->create_subscription<artemis_mission_interfaces::msg::SiteMetadata>(
    site_metadata_topic, metadata_qos,
    [this](const artemis_mission_interfaces::msg::SiteMetadata & msg) {
      this->onMissionSiteMetadata(msg);
    });

  sky_tracker_sun_subscription_ =
    this->create_subscription<artemis_mission_interfaces::msg::SkyObject>(
    sun_topic, 10,
    [this](const artemis_mission_interfaces::msg::SkyObject & msg) {
      this->onSkyTrackerSun(msg);
    });

  RCLCPP_INFO(
    this->get_logger(),
    "Lunar Illuminator waiting for site metadata on %s.",
    site_metadata_topic.c_str());
}

void IlluminatorNode::onMissionSiteMetadata(
  const artemis_mission_interfaces::msg::SiteMetadata & msg)
{
  if (msg.site_id.empty()) {
    RCLCPP_ERROR(
      this->get_logger(),
      "Site metadata carried an empty site_id; ignoring it.");
    return;
  }

  // Latched metadata is re-delivered; the store keeps the Sun for the same
  // site, so only a real change is worth a log line.
  sim_illuminator_->setMissionSite(msg);
  if (msg.site_id != mission_site_id_) {
    mission_site_id_ = msg.site_id;
    RCLCPP_INFO(
      this->get_logger(), "Illuminating '%s'.", msg.display_name.c_str());
  }
}

void IlluminatorNode::onSkyTrackerSun(
  const artemis_mission_interfaces::msg::SkyObject & msg)
{
  if (mission_site_id_.empty()) {
    RCLCPP_WARN_THROTTLE(
      this->get_logger(), *this->get_clock(), kWarnThrottleMs,
      "Dropping sun updates until site metadata names the site.");
    return;
  }

  // Elevation below the horizon is stored too: what night looks like is the
  // scene's business, not the illuminator's.
  sim_illuminator_->updateSimSun(msg);
}

}  // namespace lunar_illuminator
