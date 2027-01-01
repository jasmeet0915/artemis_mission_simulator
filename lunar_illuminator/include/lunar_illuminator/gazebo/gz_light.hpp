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

#ifndef LUNAR_ILLUMINATOR__GAZEBO__GZ_LIGHT_HPP_
#define LUNAR_ILLUMINATOR__GAZEBO__GZ_LIGHT_HPP_

#include <string>

#include "geometry_msgs/msg/vector3.hpp"
#include "gz/msgs/light.pb.h"

namespace lunar_illuminator
{
namespace gazebo
{

/// Gazebo world name for a site id, e.g. "shackleton_rim" -> "shackleton_rim_world".
/**
 * The naming convention of our Gazebo world files. Returns an empty string for
 * an empty site id so callers never build a topic against a half-formed name.
 */
std::string gazeboWorldNameForSite(const std::string & site_id);

/// Gazebo's light update topic for a world: /world/<world_name>/light_config.
/**
 * Returns an empty string for an empty world name so callers never advertise
 * "/world//light_config".
 */
std::string lightConfigTopic(const std::string & world_name);

/// Rotates a local ENU direction into the axes the site terrain is drawn in.
/**
 * Workaround for Gazebo's heightmap visual ignoring its pose rotation: the
 * terrain cannot be turned to face East/North, so it stays in its DEM's grid
 * axes and the Sun is turned instead.
 *
 * The DEMs are south polar stereographic with longitude 0 along grid +Y, so
 * the grid is ENU turned about Up by the site longitude.
 */
geometry_msgs::msg::Vector3 enuToTerrainGrid(
  const geometry_msgs::msg::Vector3 & direction_enu,
  double site_longitude_deg);

/// Copy of the light template pointing away from the Sun.
/**
 * gz.msgs.Light's direction is the way the light travels, from the Sun into
 * the scene, so it is the negated Sun direction (both in world axes). Nothing
 * else in the template changes: Gazebo replaces rather than merges the light
 * component, so a message carrying only a direction would zero the colours and
 * intensity and black the scene out.
 */
gz::msgs::Light orientSunLight(
  const gz::msgs::Light & light_template,
  const geometry_msgs::msg::Vector3 & sun_direction);

}  // namespace gazebo
}  // namespace lunar_illuminator

#endif  // LUNAR_ILLUMINATOR__GAZEBO__GZ_LIGHT_HPP_
