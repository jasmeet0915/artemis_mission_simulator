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

#include "gz/msgs/light.pb.h"
#include "lunar_illuminator/sun_direction.hpp"

namespace lunar_illuminator
{
namespace gazebo
{

/// Gazebo's light update topic for a world: /world/<world_name>/light_config.
/**
 * Returns an empty string for an empty world name so callers never advertise
 * "/world//light_config".
 */
std::string lightConfigTopic(const std::string & world_name);

/// Copy of the light template with only its direction set.
/**
 * The full message goes out on every update because Gazebo replaces rather
 * than merges the light component: a message carrying only a direction would
 * zero the colours and intensity and black the scene out.
 */
gz::msgs::Light withDirection(
  const gz::msgs::Light & light_template, const Vector3 & direction);

}  // namespace gazebo
}  // namespace lunar_illuminator

#endif  // LUNAR_ILLUMINATOR__GAZEBO__GZ_LIGHT_HPP_
