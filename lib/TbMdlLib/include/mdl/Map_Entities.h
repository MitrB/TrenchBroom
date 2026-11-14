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

} // namespace tb::mdl
