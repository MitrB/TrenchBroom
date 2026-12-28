/*
 This file is part of TrenchBroom.

 TrenchBroom is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 TrenchBroom is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with TrenchBroom. If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once

#include "vm/mat.h"
#include "vm/vec.h"

#include <string>
#include <utility>
#include <vector>

// fork: poses of a brush entity (a moving platform).
//
// The entity lists point entities in `target_poses` properties. It tracks where it is
// built in its own `origin` and `angles` properties (its frame), which move with it. A
// pose moves it from where it is built by T(pose) * T(frame)^-1, so its frame ends up on
// the pose. The game applies the same transforms and starts it on its start node, else
// its first pose, wherever it was left in the map.

namespace tb::mdl
{
class EntityLinkManager;
class EntityNode;
class EntityNodeBase;
struct PropertyDefinition;

// Where a point entity is and which way it faces: its origin and rotation.
vm::mat4x4d poseTransform(const EntityNodeBase& node);

// Where a brush entity is and which way it faces: its `origin` (else the center of its
// bounds) and `angles`.
vm::mat4x4d entityFrame(const EntityNode& entityNode);

// The pivot a brush entity gets when it has no `origin` yet: the center of its brushes
// textured `origin`, else the center of its bounds.
vm::vec3d defaultPivot(const EntityNode& entityNode);

std::vector<const PropertyDefinition*> getPoseListPropertyDefinitions(
  const EntityNodeBase& entityNode);

// The poses named in the given property, in order. Names that don't resolve are skipped.
std::vector<EntityNodeBase*> listedPoses(
  const EntityNodeBase& entityNode,
  const EntityLinkManager& entityLinkManager,
  const std::string& key);

// Whether the target is one of the source's poses.
bool isPoseLink(const EntityNodeBase& sourceNode, const EntityNodeBase& targetNode);

// fork: grids. A brush entity's single pose (`target_pose`) is the start node of a grid:
// entities of that class wired by links, directly or through waypoints (entities of its
// pose list's class). The key of that single pose, or empty if it has none.
std::string gridStartKey(const EntityNodeBase& entityNode);

// Whether the entity has a start node, so it takes grid routes instead of its poses. A
// name that doesn't resolve (the node was deleted) doesn't count.
bool hasGrid(
  const EntityNodeBase& entityNode, const EntityLinkManager& entityLinkManager);

// The classname of the start node, from the FGD; empty if it names none.
std::string gridNodeClassname(const EntityNodeBase& entityNode);

// The classname of the grid's waypoints: its first pose list's class, or empty.
std::string gridWaypointClassname(const EntityNodeBase& entityNode);

// The key `from` links a new grid vertex with: its two-way list (`target_links`) or its
// one-way list (`target_destinations`). Empty if it has none.
std::string gridLinkKey(const EntityNodeBase& from, bool twoWay);

// Whether the source names the target in a two-way link property (`target_links`).
bool isTwoWayLink(const EntityNodeBase& sourceNode, const EntityNodeBase& targetNode);

// Whether some entity lists this one as a pose.
bool isPose(const EntityNodeBase& node, const EntityLinkManager& entityLinkManager);

// The entities that list this one as a pose.
std::vector<EntityNodeBase*> poseOwners(
  const EntityNodeBase& node, const EntityLinkManager& entityLinkManager);

// Every listed pose with the transform that moves the entity from where it is built to
// that pose. A single pose (`target_pose`, a grid's start node) also brings every grid
// node and waypoint reachable from it through links. Empty if the entity lists no poses.
std::vector<std::pair<const EntityNodeBase*, vm::mat4x4d>> poseOffsets(
  const EntityNode& entityNode, const EntityLinkManager& entityLinkManager);

} // namespace tb::mdl
