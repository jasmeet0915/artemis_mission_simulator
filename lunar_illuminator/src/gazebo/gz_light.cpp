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

#include <cmath>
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

geometry_msgs::msg::Vector3 enuToTerrainGrid(
  const geometry_msgs::msg::Vector3 & direction_enu,
  double site_longitude_deg)
{
  const double longitude = site_longitude_deg * M_PI / 180.0;
  const double cos_lon = std::cos(longitude);
  const double sin_lon = std::sin(longitude);

  geometry_msgs::msg::Vector3 direction_grid;
  direction_grid.x = cos_lon * direction_enu.x + sin_lon * direction_enu.y;
  direction_grid.y = -sin_lon * direction_enu.x + cos_lon * direction_enu.y;
  direction_grid.z = direction_enu.z;
  return direction_grid;
}

gz::msgs::Light orientSunLight(
  const gz::msgs::Light & light_template,
  const geometry_msgs::msg::Vector3 & sun_direction)
{
  gz::msgs::Light msg = light_template;
  msg.mutable_direction()->set_x(-sun_direction.x);
  msg.mutable_direction()->set_y(-sun_direction.y);
  msg.mutable_direction()->set_z(-sun_direction.z);
  return msg;
}

}  // namespace gazebo
}  // namespace lunar_illuminator
