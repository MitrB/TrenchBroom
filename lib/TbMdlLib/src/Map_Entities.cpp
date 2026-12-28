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

#include "mdl/Map_Entities.h"

#include "mdl/ApplyAndSwap.h"
#include "mdl/BrushNode.h"
#include "mdl/Entity.h"
#include "mdl/EntityColorPropertyValue.h"
#include "mdl/EntityDefinition.h"
#include "mdl/EntityDefinitionUtils.h"
#include "mdl/EntityLinkManager.h"
#include "mdl/EntityNode.h"
#include "mdl/EntityPoses.h"
#include "mdl/EntityProperties.h"
#include "mdl/GameInfo.h"
#include "mdl/GroupNode.h"
#include "mdl/LayerNode.h"
#include "mdl/LinkedGroupUtils.h"
#include "mdl/Map.h"
#include "mdl/Map_Geometry.h"
#include "mdl/Map_Groups.h"
#include "mdl/Map_Nodes.h"
#include "mdl/Map_Selection.h"
#include "mdl/ModelUtils.h"
#include "mdl/NodeIndex.h"
#include "mdl/PatchNode.h"
#include "mdl/Transaction.h"
#include "mdl/WorldNode.h"

#include "kd/contracts.h"
#include "kd/overload.h"
#include "kd/ranges/contains.h"
#include "kd/ranges/to.h"
#include "kd/string_utils.h"

#include <algorithm>
#include <memory>
#include <ranges>

namespace tb::mdl
{
namespace
{

Result<std::string> convertEntityColor(
  const std::string_view str, const ColorRange::Type colorRange)
{
  return Color::parse(str) | kdl::transform([&](const auto& color) {
           return toColorRange(color, colorRange).toString();
         });
}

/**
 * Search the given linked groups for an entity node at the given node path, and return
 * its unprotected value for the given property key.
 */
std::optional<std::string> findUnprotectedPropertyValue(
  const std::string& key, const std::vector<EntityNodeBase*>& linkedEntities)
{
  for (const auto* entityNode : linkedEntities)
  {
    if (!kdl::ranges::contains(entityNode->entity().protectedProperties(), key))
    {
      if (const auto* value = entityNode->entity().property(key))
      {
        return *value;
      }
    }
  }
  return std::nullopt;
}

/**
 * Find the unprotected property value of the given key in the corresponding linked
 * nodes of the given entity nodes. This value is used to restore the original value
 * when a property is set from protected to unprotected.
 */
std::optional<std::string> findUnprotectedPropertyValue(
  const std::string& key, const EntityNodeBase& entityNode, WorldNode& worldNode)
{
  const auto linkedNodes = collectLinkedNodes({&worldNode}, entityNode);
  if (linkedNodes.size() > 1)
  {
    if (const auto value = findUnprotectedPropertyValue(key, linkedNodes))
    {
      return value;
    }
  }

  return std::nullopt;
}

} // namespace

EntityNode* createPointEntity(
  Map& map, const EntityDefinition& definition, const vm::vec3d& delta)
{
  contract_pre(getType(definition) == EntityDefinitionType::Point);

  auto entity = Entity{{{EntityPropertyKeys::Classname, definition.name}}};

  if (map.worldNode().entityPropertyConfig().setDefaultProperties)
  {
    mdl::setDefaultProperties(definition, entity, SetDefaultPropertyMode::SetAll);
  }

  auto transaction = Transaction{map, "Create " + definition.name};
  deselectAll(map);
  auto* entityNode =
    addNode(map, parentForNodes(map), std::make_unique<EntityNode>(std::move(entity)));
  if (!entityNode)
  {
    transaction.cancel();
    return nullptr;
  }
  selectNodes(map, {entityNode});
  if (!transformSelection(map, "Translate Objects", vm::translation_matrix(delta)))
  {
    transaction.cancel();
    return nullptr;
  }

  if (!transaction.commit())
  {
    return nullptr;
  }

  return entityNode;
}

EntityNode* createBrushEntity(Map& map, const EntityDefinition& definition)
{
  contract_pre(getType(definition) == EntityDefinitionType::Brush);
  contract_pre(map.selection().hasOnlyGeometryNodes());

  const auto nodes = map.selection().nodes;
  contract_assert(!nodes.empty());

  // if all nodes belong to the same entity, and that entity is not worldspawn, copy
  // its properties
  const auto* containingEntity = findContainingEntity(*nodes.front());
  auto entity =
    (containingEntity && containingEntity != &map.worldNode()
     && std::all_of(
       std::next(nodes.begin()),
       nodes.end(),
       [&](const auto* node) { return findContainingEntity(*node) == containingEntity; }))
      ? containingEntity->entity()
      : Entity{};

  entity.addOrUpdateProperty(EntityPropertyKeys::Classname, definition.name);

  if (map.worldNode().entityPropertyConfig().setDefaultProperties)
  {
    mdl::setDefaultProperties(definition, entity, SetDefaultPropertyMode::SetAll);
  }

  auto transaction = Transaction{map, "Create " + definition.name};
  deselectAll(map);
  auto* entityNode =
    addNode(map, parentForNodes(map), std::make_unique<EntityNode>(std::move(entity)));
  if (!entityNode)
  {
    transaction.cancel();
    return nullptr;
  }
  if (!reparentNodes(map, {{entityNode, nodes}}))
  {
    transaction.cancel();
    return nullptr;
  }
  selectNodes(map, nodes);

  if (!transaction.commit())
  {
    return nullptr;
  }

  return entityNode;
}

bool setEntityProperty(
  Map& map,
  const std::string& key,
  const std::string& value,
  const bool defaultToProtected)
{
  const auto entityNodes = map.selection().allEntities();
  return applyAndSwap(
    map,
    "Set Property",
    entityNodes,
    collectContainingGroups(kdl::vec_static_cast<Node*>(entityNodes)),
    kdl::overload(
      [](Layer&) { return true; },
      [](Group&) { return true; },
      [&](Entity& entity) {
        entity.addOrUpdateProperty(key, value, defaultToProtected);
        return true;
      },
      [](Brush&) { return true; },
      [](BezierPatch&) { return true; }));
}

bool renameEntityProperty(Map& map, const std::string& oldKey, const std::string& newKey)
{
  const auto entityNodes = map.selection().allEntities();
  return applyAndSwap(
    map,
    "Rename Property",
    entityNodes,
    collectContainingGroups(kdl::vec_static_cast<Node*>(entityNodes)),
    kdl::overload(
      [](Layer&) { return true; },
      [](Group&) { return true; },
      [&](Entity& entity) {
        entity.renameProperty(oldKey, newKey);
        return true;
      },
      [](Brush&) { return true; },
      [](BezierPatch&) { return true; }));
}

bool removeEntityProperty(Map& map, const std::string& key)
{
  const auto entityNodes = map.selection().allEntities();
  return applyAndSwap(
    map,
    "Remove Property",
    entityNodes,
    collectContainingGroups(kdl::vec_static_cast<Node*>(entityNodes)),
    kdl::overload(
      [](Layer&) { return true; },
      [](Group&) { return true; },
      [&](Entity& entity) {
        entity.removeProperty(key);
        return true;
      },
      [](Brush&) { return true; },
      [](BezierPatch&) { return true; }));
}

bool setEntityColorProperty(Map& map, const std::string& key, const Rgb& newColor)
{
  const auto entityNodes = map.selection().allEntities();
  return applyAndSwap(
    map,
    "Set Color",
    entityNodes,
    collectContainingGroups(kdl::vec_static_cast<Node*>(entityNodes)),
    kdl::overload(
      [](Layer&) { return true; },
      [](Group&) { return true; },
      [&](Entity& entity) {
        const auto* oldValue = entity.property(key);
        const auto extraComponents =
          oldValue
            ? parseEntityColorPropertyValue(entity.definition(), key, *oldValue)
                | kdl::transform(
                  [](const auto& oldColor) { return oldColor.extraComponents; })
                | kdl::transform_error([](const auto&) { return std::vector<float>{}; })
                | kdl::value()
            : std::vector<float>{};

        return entityColorPropertyToString(
                 entity.definition(), key, {newColor, extraComponents})
               | kdl::transform([&](const auto& newValueStr) {
                   entity.addOrUpdateProperty(key, newValueStr);
                 })
               | kdl::is_success();
      },
      [](Brush&) { return true; },
      [](BezierPatch&) { return true; }));
}

bool convertEntityColorRange(Map& map, const std::string& key, ColorRange::Type range)
{
  const auto entityNodes = map.selection().allEntities();
  return applyAndSwap(
    map,
    "Convert Color",
    entityNodes,
    collectContainingGroups(kdl::vec_static_cast<Node*>(entityNodes)),
    kdl::overload(
      [](Layer&) { return true; },
      [](Group&) { return true; },
      [&](Entity& entity) {
        if (const auto* oldValue = entity.property(key))
        {
          return convertEntityColor(*oldValue, range)
                 | kdl::transform(
                   [&](const auto& value) { entity.addOrUpdateProperty(key, value); })
                 | kdl::is_success();
        }
        return true;
      },
      [](Brush&) { return true; },
      [](BezierPatch&) { return true; }));
}

bool updateEntitySpawnflag(
  Map& map, const std::string& key, const size_t flagIndex, const bool setFlag)
{
  const auto entityNodes = map.selection().allEntities();
  return applyAndSwap(
    map,
    setFlag ? "Set Spawnflag" : "Unset Spawnflag",
    entityNodes,
    collectContainingGroups(kdl::vec_static_cast<Node*>(entityNodes)),
    kdl::overload(
      [](Layer&) { return true; },
      [](Group&) { return true; },
      [&](Entity& entity) {
        const auto* strValue = entity.property(key);
        int intValue = strValue ? kdl::str_to_int(*strValue).value_or(0) : 0;
        const int flagValue = (1 << flagIndex);

        intValue = setFlag ? intValue | flagValue : intValue & ~flagValue;
        entity.addOrUpdateProperty(key, kdl::str_to_string(intValue));

        return true;
      },
      [](Brush&) { return true; },
      [](BezierPatch&) { return true; }));
}

bool setProtectedEntityProperty(Map& map, const std::string& key, const bool value)
{
  const auto entityNodes = map.selection().allEntities();

  auto nodesToUpdate = std::vector<std::pair<Node*, NodeContents>>{};
  for (auto* entityNode : entityNodes)
  {
    auto entity = entityNode->entity();
    auto protectedProperties = entity.protectedProperties();
    if (value && !kdl::ranges::contains(protectedProperties, key))
    {
      protectedProperties.push_back(key);
    }
    else if (!value && kdl::ranges::contains(protectedProperties, key))
    {
      if (
        const auto newValue =
          findUnprotectedPropertyValue(key, *entityNode, map.worldNode()))
      {
        entity.addOrUpdateProperty(key, *newValue);
      }

      protectedProperties = kdl::vec_erase(std::move(protectedProperties), key);
    }
    entity.setProtectedProperties(std::move(protectedProperties));
    nodesToUpdate.emplace_back(entityNode, std::move(entity));
  }

  return updateNodeContents(
    map,
    "Set Protected Property",
    nodesToUpdate,
    collectContainingGroups(kdl::vec_static_cast<Node*>(entityNodes)));
}

bool clearProtectedEntityProperties(Map& map)
{
  const auto entityNodes = map.selection().allEntities();

  auto nodesToUpdate = std::vector<std::pair<Node*, NodeContents>>{};
  for (auto* entityNode : entityNodes)
  {
    if (entityNode->entity().protectedProperties().empty())
    {
      continue;
    }

    const auto linkedEntities = collectLinkedNodes({&map.worldNode()}, *entityNode);
    if (linkedEntities.size() <= 1)
    {
      continue;
    }

    auto entity = entityNode->entity();
    for (const auto& key : entity.protectedProperties())
    {
      if (const auto newValue = findUnprotectedPropertyValue(key, linkedEntities))
      {
        entity.addOrUpdateProperty(key, *newValue);
      }
    }

    entity.setProtectedProperties({});
    nodesToUpdate.emplace_back(entityNode, std::move(entity));
  }

  return updateNodeContents(
    map,
    "Clear Protected Properties",
    nodesToUpdate,
    collectContainingGroups(kdl::vec_static_cast<Node*>(entityNodes)));
}

bool canClearProtectedEntityProperties(const Map& map)
{
  const auto entityNodes = map.selection().allEntities();
  if (
    entityNodes.empty()
    || (entityNodes.size() == 1u && entityNodes.front() == &map.worldNode()))
  {
    return false;
  }

  return canUpdateLinkedGroups(kdl::vec_static_cast<Node*>(entityNodes));
}

void setDefaultEntityProperties(Map& map, const SetDefaultPropertyMode mode)
{
  const auto entityNodes = map.selection().allEntities();
  applyAndSwap(
    map,
    "Reset Default Properties",
    entityNodes,
    collectContainingGroups(kdl::vec_static_cast<Node*>(entityNodes)),
    kdl::overload(
      [](Layer&) { return true; },
      [](Group&) { return true; },
      [&](Entity& entity) {
        if (const auto* definition = entity.definition())
        {
          mdl::setDefaultProperties(*definition, entity, mode);
        }
        return true;
      },
      [](Brush&) { return true; },
      [](BezierPatch&) { return true; }));
}

namespace
{

const std::string& linkTargetKey(const EntityNodeBase& targetNode)
{
  const auto keys = getLinkTargetPropertyDefinitions(targetNode.entity().definition());
  return keys.empty() ? EntityPropertyKeys::Targetname : keys.front()->key;
}

std::string linkName(const EntityNodeBase& targetNode)
{
  const auto* name = targetNode.entity().property(linkTargetKey(targetNode));
  return name ? *name : std::string{};
}

bool isLinkListProperty(const Entity& sourceEntity, const std::string& sourceKey)
{
  const auto* definition = getPropertyDefinition(sourceEntity.definition(), sourceKey);
  const auto* linkSource =
    definition ? std::get_if<PropertyValueTypes::LinkSource>(&definition->valueType)
               : nullptr;
  return linkSource && linkSource->list;
}

bool isLinkedTo(
  const EntityNodeBase& sourceNode, const std::string& sourceKey, const std::string& name)
{
  const auto* value = sourceNode.entity().property(sourceKey);
  return value && kdl::ranges::contains(kdl::str_split(*value, " "), name);
}

std::string makeUniqueLinkName(const Map& map, const std::string& classname)
{
  for (auto i = std::size_t{1};; ++i)
  {
    auto name = classname + "_" + std::to_string(i);
    // The node index also holds each word of space-separated values.
    if (map.findNodes<EntityNodeBase>(NodeIndex::escapePattern(name)).empty())
    {
      return name;
    }
  }
}

template <typename F>
bool updateEntities(Map& map, const std::vector<EntityNodeBase*>& nodes, F updateEntity)
{
  return applyAndSwap(
    map,
    "Set Property",
    nodes,
    collectContainingGroups(kdl::vec_static_cast<Node*>(nodes)),
    kdl::overload(
      [](Layer&) { return true; },
      [](Group&) { return true; },
      [&](Entity& entity) {
        updateEntity(entity);
        return true;
      },
      [](Brush&) { return true; },
      [](BezierPatch&) { return true; }));
}

} // namespace

bool isEntityLinked(
  const std::vector<EntityNodeBase*>& sourceNodes,
  const EntityNodeBase& targetNode,
  const std::string& sourceKey)
{
  const auto name = linkName(targetNode);
  return !name.empty() && !sourceNodes.empty()
         && std::ranges::all_of(sourceNodes, [&](const auto* sourceNode) {
              return isLinkedTo(*sourceNode, sourceKey, name);
            });
}

bool toggleEntityLink(
  Map& map,
  const std::vector<EntityNodeBase*>& sourceNodes,
  EntityNodeBase& targetNode,
  const std::string& sourceKey)
{
  if (sourceNodes.empty())
  {
    return false;
  }

  const auto unlink = isEntityLinked(sourceNodes, targetNode, sourceKey);
  auto transaction = Transaction{map, unlink ? "Unlink Entities" : "Link Entities"};

  auto name = linkName(targetNode);
  if (name.empty())
  {
    name = makeUniqueLinkName(map, targetNode.entity().classname());
    const auto& targetKey = linkTargetKey(targetNode);
    if (!updateEntities(map, {&targetNode}, [&](Entity& entity) {
          entity.addOrUpdateProperty(targetKey, name);
        }))
    {
      transaction.cancel();
      return false;
    }
  }

  const auto updated = updateEntities(map, sourceNodes, [&](Entity& entity) {
    const auto* value = entity.property(sourceKey);
    auto names = value ? kdl::str_split(*value, " ") : std::vector<std::string>{};
    std::erase(names, name);
    if (!unlink)
    {
      if (isLinkListProperty(entity, sourceKey))
      {
        names.push_back(name);
      }
      else
      {
        names = {name};
      }
    }
    entity.addOrUpdateProperty(sourceKey, kdl::str_join(names.begin(), names.end(), " "));
  });

  if (!updated)
  {
    transaction.cancel();
    return false;
  }
  return transaction.commit();
}

bool canLinkEntity(
  const EntityNodeBase& sourceNode,
  const std::string& sourceKey,
  const EntityNodeBase& targetNode)
{
  const auto* definition =
    getPropertyDefinition(sourceNode.entity().definition(), sourceKey);
  const auto* linkSource =
    definition ? std::get_if<PropertyValueTypes::LinkSource>(&definition->valueType)
               : nullptr;
  return linkSource
         && (linkSource->targetClasses.empty()
             || kdl::ranges::contains(
               kdl::str_split(linkSource->targetClasses, "|"),
               targetNode.entity().classname()));
}

bool toggleEntityLinkTargets(
  Map& map,
  EntityNodeBase& sourceNode,
  const std::vector<EntityNodeBase*>& targetNodes,
  const std::string& sourceKey)
{
  const auto allLinked = std::ranges::all_of(targetNodes, [&](const auto* targetNode) {
    return isEntityLinked({&sourceNode}, *targetNode, sourceKey);
  });

  auto transaction = Transaction{map, allLinked ? "Unlink Entities" : "Link Entities"};
  for (auto* targetNode : targetNodes)
  {
    // Toggle only the ones that differ: unlink all, or link the missing ones.
    if (
      isEntityLinked({&sourceNode}, *targetNode, sourceKey) == allLinked
      && !toggleEntityLink(map, {&sourceNode}, *targetNode, sourceKey))
    {
      transaction.cancel();
      return false;
    }
  }
  return transaction.commit();
}

std::string poseClassname(
  const Map& map, const EntityNode& entityNode, const std::string& poseListKey)
{
  const auto* definition =
    getPropertyDefinition(entityNode.entity().definition(), poseListKey);
  const auto* linkSource =
    definition ? std::get_if<PropertyValueTypes::LinkSource>(&definition->valueType)
               : nullptr;
  if (!linkSource || !linkSource->poses)
  {
    return {};
  }
  if (!linkSource->targetClasses.empty())
  {
    return linkSource->targetClasses;
  }
  const auto poses = listedPoses(entityNode, map.entityLinkManager(), poseListKey);
  return poses.empty() ? std::string{} : poses.back()->entity().classname();
}

EntityNode* createEntityPose(
  Map& map, EntityNode& entityNode, const std::string& poseListKey)
{
  const auto classname = poseClassname(map, entityNode, poseListKey);
  if (classname.empty())
  {
    return nullptr;
  }

  // The entity starts tracking its frame on its first pose.
  const auto& entity = entityNode.entity();
  const auto hasOrigin = entity.hasProperty(EntityPropertyKeys::Origin);
  const auto origin = hasOrigin ? entity.origin() : defaultPivot(entityNode);
  const auto* anglesValue = entity.property(EntityPropertyKeys::Angles);
  const auto angles = anglesValue ? *anglesValue : std::string{"0 0 0"};

  const auto name = makeUniqueLinkName(map, classname);
  auto pose = Entity{{
    {EntityPropertyKeys::Classname, classname},
    {EntityPropertyKeys::Targetname, name},
    {EntityPropertyKeys::Angles, angles},
  }};
  pose.setOrigin(origin);

  auto transaction = Transaction{map, "Create Pose"};
  auto* poseNode =
    addNode(map, parentForNodes(map), std::make_unique<EntityNode>(std::move(pose)));
  if (!poseNode || !updateEntities(map, {&entityNode}, [&](Entity& updated) {
        if (!hasOrigin)
        {
          updated.setOrigin(origin);
        }
        if (!anglesValue)
        {
          updated.addOrUpdateProperty(EntityPropertyKeys::Angles, angles);
        }
        const auto* value = updated.property(poseListKey);
        auto names = value ? kdl::str_split(*value, " ") : std::vector<std::string>{};
        if (!isLinkListProperty(updated, poseListKey))
        {
          names.clear(); // fork: a single pose (`target_pose`) is replaced
        }
        names.push_back(name);
        updated.addOrUpdateProperty(
          poseListKey, kdl::str_join(names.begin(), names.end(), " "));
      }))
  {
    transaction.cancel();
    return nullptr;
  }
  return transaction.commit() ? static_cast<EntityNode*>(poseNode) : nullptr;
}

bool moveEntityToPose(Map& map, EntityNode& entityNode, const EntityNodeBase& poseNode)
{
  for (const auto& [pose, offset] : poseOffsets(entityNode, map.entityLinkManager()))
  {
    if (pose == &poseNode)
    {
      auto transaction = Transaction{map, "Move to Pose"};
      deselectAll(map);
      selectNodes(map, entityNode.children() | kdl::ranges::to<std::vector>());
      if (!transformSelection(map, "Move to Pose", offset))
      {
        transaction.cancel();
        return false;
      }
      return transaction.commit();
    }
  }
  return false;
}

bool removeEntityPoses(
  Map& map,
  EntityNode& entityNode,
  const std::string& poseListKey,
  const std::vector<std::string>& names)
{
  if (!entityNode.entity().property(poseListKey) || names.empty())
  {
    return false;
  }
  const auto poses = listedPoses(entityNode, map.entityLinkManager(), poseListKey);

  auto transaction = Transaction{map, "Remove Poses"};
  if (!updateEntities(map, {&entityNode}, [&](Entity& entity) {
        auto kept = kdl::str_split(*entity.property(poseListKey), " ");
        std::erase_if(
          kept, [&](const auto& name) { return kdl::ranges::contains(names, name); });
        entity.addOrUpdateProperty(
          poseListKey, kdl::str_join(kept.begin(), kept.end(), " "));
      }))
  {
    transaction.cancel();
    return false;
  }

  // Delete the removed poses unless another entity still lists them.
  auto unused = std::vector<Node*>{};
  for (auto* pose : poses)
  {
    const auto& links = map.entityLinkManager().linksTo(*pose);
    if (
      kdl::ranges::contains(names, linkName(*pose))
      && std::ranges::all_of(
        links | std::views::values, [](const auto& ends) { return ends.empty(); }))
    {
      unused.push_back(pose);
    }
  }
  if (!unused.empty())
  {
    removeNodes(map, unused);
  }
  return transaction.commit();
}

bool clearEntityPoses(Map& map, EntityNode& entityNode, const std::string& poseListKey)
{
  const auto* value = entityNode.entity().property(poseListKey);
  return value
         && removeEntityPoses(map, entityNode, poseListKey, kdl::str_split(*value, " "));
}

bool moveEntityPose(
  Map& map,
  EntityNode& entityNode,
  const std::string& poseListKey,
  const EntityNodeBase& poseNode,
  const int offset)
{
  const auto* value = entityNode.entity().property(poseListKey);
  auto names = value ? kdl::str_split(*value, " ") : std::vector<std::string>{};
  const auto from = std::ranges::find(names, linkName(poseNode)) - names.begin();
  const auto to = from + offset;
  if (from == std::ssize(names) || to < 0 || to >= std::ssize(names))
  {
    return false;
  }
  std::swap(names[size_t(from)], names[size_t(to)]);

  auto transaction = Transaction{map, "Reorder Poses"};
  if (!updateEntities(map, {&entityNode}, [&](Entity& entity) {
        entity.addOrUpdateProperty(
          poseListKey, kdl::str_join(names.begin(), names.end(), " "));
      }))
  {
    transaction.cancel();
    return false;
  }
  return transaction.commit();
}

EntityNode* createGridVertex(
  Map& map,
  EntityNode& entityNode,
  const std::string& classname,
  EntityNodeBase* from,
  const bool twoWay)
{
  const auto startKey = gridStartKey(entityNode);
  const auto linkKey = from ? gridLinkKey(*from, twoWay) : std::string{};
  if (startKey.empty() || classname.empty() || (from && linkKey.empty()))
  {
    return nullptr;
  }

  // At the entity's frame, like a pose; the entity starts tracking it if it doesn't yet.
  const auto& entity = entityNode.entity();
  const auto hasOrigin = entity.hasProperty(EntityPropertyKeys::Origin);
  const auto origin = hasOrigin ? entity.origin() : defaultPivot(entityNode);
  const auto* anglesValue = entity.property(EntityPropertyKeys::Angles);
  const auto angles = anglesValue ? *anglesValue : std::string{"0 0 0"};
  const auto makeStart = !from && !hasGrid(entityNode, map.entityLinkManager());

  const auto name = makeUniqueLinkName(map, classname);
  auto vertex = Entity{{
    {EntityPropertyKeys::Classname, classname},
    {EntityPropertyKeys::Targetname, name},
    {EntityPropertyKeys::Angles, angles},
  }};
  vertex.setOrigin(origin);

  auto transaction = Transaction{map, "Create Grid Node"};
  auto* vertexNode =
    addNode(map, parentForNodes(map), std::make_unique<EntityNode>(std::move(vertex)));
  if (
    !vertexNode || !updateEntities(map, {&entityNode}, [&](Entity& updated) {
      if (!hasOrigin)
      {
        updated.setOrigin(origin);
      }
      if (!anglesValue)
      {
        updated.addOrUpdateProperty(EntityPropertyKeys::Angles, angles);
      }
      if (makeStart)
      {
        updated.addOrUpdateProperty(startKey, name);
      }
    })
    || (from && !updateEntities(map, {from}, [&](Entity& updated) {
          const auto* value = updated.property(linkKey);
          auto names = value ? kdl::str_split(*value, " ") : std::vector<std::string>{};
          names.push_back(name);
          updated.addOrUpdateProperty(
            linkKey, kdl::str_join(names.begin(), names.end(), " "));
        })))
  {
    transaction.cancel();
    return nullptr;
  }
  return transaction.commit() ? static_cast<EntityNode*>(vertexNode) : nullptr;
}

bool setGridStart(Map& map, EntityNode& entityNode, const EntityNodeBase& node)
{
  const auto startKey = gridStartKey(entityNode);
  const auto* name = node.entity().property(EntityPropertyKeys::Targetname);
  if (startKey.empty() || !name)
  {
    return false;
  }

  auto transaction = Transaction{map, "Set Start Node"};
  if (
    !updateEntities(
      map,
      {&entityNode},
      [&](Entity& entity) { entity.addOrUpdateProperty(startKey, *name); })
    || !moveEntityToPose(map, entityNode, node))
  {
    transaction.cancel();
    return false;
  }
  return transaction.commit();
}

std::vector<EntityNode*> gridOwners(Map& map, const EntityNodeBase& vertex)
{
  auto result = std::vector<EntityNode*>{};
  map.worldNode().accept(kdl::overload(
    [](auto&& thisLambda, WorldNode& worldNode) { worldNode.visitChildren(thisLambda); },
    [](auto&& thisLambda, LayerNode& layerNode) { layerNode.visitChildren(thisLambda); },
    [](auto&& thisLambda, GroupNode& groupNode) { groupNode.visitChildren(thisLambda); },
    [&](EntityNode& entityNode) {
      if (
        entityNode.hasChildren() && hasGrid(entityNode, map.entityLinkManager())
        && std::ranges::any_of(
          poseOffsets(entityNode, map.entityLinkManager()),
          [&](const auto& offset) { return offset.first == &vertex; }))
      {
        result.push_back(&entityNode);
      }
    },
    [](BrushNode&) {},
    [](PatchNode&) {}));
  return result;
}

} // namespace tb::mdl
