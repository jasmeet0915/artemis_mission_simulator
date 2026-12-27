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

#include "lunar_illuminator/gazebo/gz_light.hpp"

#include <string>

namespace lunar_illuminator
{
namespace gazebo
{

std::string gazeboWorldNameForSite(const std::string & site_id)
{
  if (site_id.empty()) {
    return {};
  }
  return site_id + "_world";
}

std::string lightConfigTopic(const std::string & world_name)
{
  if (world_name.empty()) {
    return {};
  }
  return "/world/" + world_name + "/light_config";
}

gz::msgs::Light orientSunLight(
  const gz::msgs::Light & light_template,
  const geometry_msgs::msg::Vector3 & sun_direction_enu)
{
  gz::msgs::Light msg = light_template;
  msg.mutable_direction()->set_x(-sun_direction_enu.x);
  msg.mutable_direction()->set_y(-sun_direction_enu.y);
  msg.mutable_direction()->set_z(-sun_direction_enu.z);
  return msg;
}

}  // namespace gazebo
}  // namespace lunar_illuminator
