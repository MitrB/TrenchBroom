/*
 Copyright (C) 2025 Kristian Duske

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

#include "mdl/ColorRange.h"

#include "vm/vec.h"

#include <string>
#include <vector>

namespace tb::mdl
{
class EntityNode;
class EntityNodeBase;
class Map;

enum class SetDefaultPropertyMode;

struct EntityColorPropertyValue;
struct EntityDefinition;

EntityNode* createPointEntity(
  Map& map, const EntityDefinition& definition, const vm::vec3d& delta);
EntityNode* createBrushEntity(Map& map, const EntityDefinition& definition);

bool setEntityProperty(
  Map& map,
  const std::string& key,
  const std::string& value,
  bool defaultToProtected = false);
bool renameEntityProperty(Map& map, const std::string& oldKey, const std::string& newKey);
bool removeEntityProperty(Map& map, const std::string& key);

bool setEntityColorProperty(Map& map, const std::string& key, const Rgb& newColor);
bool convertEntityColorRange(Map& map, const std::string& key, ColorRange::Type range);
bool updateEntitySpawnflag(
  Map& map, const std::string& key, size_t flagIndex, bool setFlag);

bool setProtectedEntityProperty(Map& map, const std::string& key, bool value);
bool clearProtectedEntityProperties(Map& map);
bool canClearProtectedEntityProperties(const Map& map);

void setDefaultEntityProperties(Map& map, SetDefaultPropertyMode mode);

/**
 * Whether every source already links to the target through the given source property.
 */
bool isEntityLinked(
  const std::vector<EntityNodeBase*>& sourceNodes,
  const EntityNodeBase& targetNode,
  const std::string& sourceKey);

/**
 * Links the sources to the target through the given link source property, or unlinks them
 * if they are all linked already. A list property gets the target's name added or
 * removed; a single-name property is set to it or cleared. A target without a name gets a
 * unique one made from its classname. Done as one undoable step.
 */
bool toggleEntityLink(
  Map& map,
  const std::vector<EntityNodeBase*>& sourceNodes,
  EntityNodeBase& targetNode,
  const std::string& sourceKey);

/**
 * Whether the target may be linked through the source's link property: anything for a
 * plain link, but only the pose classname for a pose list that names one.
 */
bool canLinkEntity(
  const EntityNodeBase& sourceNode,
  const std::string& sourceKey,
  const EntityNodeBase& targetNode);

/**
 * Links the source to every target through the given property, or unlinks them all if
 * they are all linked already. One undoable step.
 */
bool toggleEntityLinkTargets(
  Map& map,
  EntityNodeBase& sourceNode,
  const std::vector<EntityNodeBase*>& targetNodes,
  const std::string& sourceKey);

/**
 * The classname a new pose in the given pose list gets: the one the FGD names, else the
 * classname of the last listed pose. Empty if neither is known.
 */
std::string poseClassname(
  const Map& map, const EntityNode& entityNode, const std::string& poseListKey);

/**
 * Records where the brush entity is now as a new pose: a point entity at its frame (see
 * EntityPoses.h) under a new unique name, appended to the pose list. On the first pose
 * the entity gets an `origin` and `angles` to track its frame. One undoable step.
 */
EntityNode* createEntityPose(
  Map& map, EntityNode& entityNode, const std::string& poseListKey);

/**
 * Moves and turns the brush entity to the given pose, the way its ghost there shows.
 * Selects the entity. One undoable step.
 */
bool moveEntityToPose(Map& map, EntityNode& entityNode, const EntityNodeBase& poseNode);

/**
 * Removes the named poses from the pose list and deletes those no other entity lists.
 * One undoable step.
 */
bool removeEntityPoses(
  Map& map,
  EntityNode& entityNode,
  const std::string& poseListKey,
  const std::vector<std::string>& names);

/**
 * Empties the pose list, deleting the poses no other entity lists. One undoable step.
 */
bool clearEntityPoses(Map& map, EntityNode& entityNode, const std::string& poseListKey);

/**
 * Moves the pose `offset` places earlier (negative) or later in the pose list.
 */
bool moveEntityPose(
  Map& map,
  EntityNode& entityNode,
  const std::string& poseListKey,
  const EntityNodeBase& poseNode,
  int offset);

// fork: grids (see EntityPoses.h).

/**
 * Creates a grid vertex of the given class (a grid node or a waypoint) where the brush
 * entity is now, linked from `from` both ways or one way; with no `from` and no start
 * node yet it becomes the start node. One undoable step.
 */
EntityNode* createGridVertex(
  Map& map,
  EntityNode& entityNode,
  const std::string& classname,
  EntityNodeBase* from,
  bool twoWay);

/**
 * Makes the grid node the brush entity's start node and moves the entity onto it. One
 * undoable step.
 */
bool setGridStart(Map& map, EntityNode& entityNode, const EntityNodeBase& node);

/**
 * The brush entities whose grid contains the vertex.
 */
std::vector<EntityNode*> gridOwners(Map& map, const EntityNodeBase& vertex);

} // namespace tb::mdl
