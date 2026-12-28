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

#include "mdl/EntityPoses.h"

#include "mdl/Brush.h"
#include "mdl/BrushFace.h"
#include "mdl/BrushNode.h"
#include "mdl/Entity.h"
#include "mdl/EntityDefinitionUtils.h"
#include "mdl/EntityLinkManager.h"
#include "mdl/EntityNode.h"
#include "mdl/EntityProperties.h"
#include "mdl/PropertyDefinition.h"

#include "kd/ranges/contains.h"
#include "kd/string_utils.h"

#include "vm/bbox.h"
#include "vm/mat_ext.h"

#include <algorithm>
#include <optional>
#include <ranges>
#include <variant>

namespace tb::mdl
{

vm::mat4x4d poseTransform(const EntityNodeBase& node)
{
  return vm::translation_matrix(node.entity().origin()) * node.entity().rotation();
}

vm::mat4x4d entityFrame(const EntityNode& entityNode)
{
  const auto& entity = entityNode.entity();
  const auto origin = entity.hasProperty(EntityPropertyKeys::Origin)
                        ? entity.origin()
                        : entityNode.logicalBounds().center();
  return vm::translation_matrix(origin) * entity.rotation();
}

vm::vec3d defaultPivot(const EntityNode& entityNode)
{
  auto originBounds = std::optional<vm::bbox3d>{};
  for (const auto* child : entityNode.children())
  {
    const auto* brushNode = dynamic_cast<const BrushNode*>(child);
    if (
      brushNode && std::ranges::all_of(brushNode->brush().faces(), [](const auto& face) {
        return face.materialName() == "origin";
      }))
    {
      originBounds = originBounds ? vm::merge(*originBounds, brushNode->logicalBounds())
                                  : brushNode->logicalBounds();
    }
  }
  return originBounds ? originBounds->center() : entityNode.logicalBounds().center();
}

std::vector<const PropertyDefinition*> getPoseListPropertyDefinitions(
  const EntityNodeBase& entityNode)
{
  auto result = std::vector<const PropertyDefinition*>{};
  for (const auto* definition :
       getLinkSourcePropertyDefinitions(entityNode.entity().definition()))
  {
    const auto* linkSource =
      std::get_if<PropertyValueTypes::LinkSource>(&definition->valueType);
    if (linkSource && linkSource->poses)
    {
      result.push_back(definition);
    }
  }
  return result;
}

std::vector<EntityNodeBase*> listedPoses(
  const EntityNodeBase& entityNode,
  const EntityLinkManager& entityLinkManager,
  const std::string& key)
{
  auto result = std::vector<EntityNodeBase*>{};
  const auto* value = entityNode.entity().property(key);
  if (!value)
  {
    return result;
  }

  const auto& linkEnds = entityLinkManager.linksFrom(entityNode, key);
  for (const auto& name : kdl::str_split(*value, " "))
  {
    for (const auto& linkEnd : linkEnds)
    {
      const auto* targetname =
        linkEnd.node->entity().property(EntityPropertyKeys::Targetname);
      if (targetname && *targetname == name)
      {
        result.push_back(linkEnd.node);
        break;
      }
    }
  }
  return result;
}

bool isPoseLink(const EntityNodeBase& sourceNode, const EntityNodeBase& targetNode)
{
  const auto* name = targetNode.entity().property(EntityPropertyKeys::Targetname);
  return name
         && std::ranges::any_of(
           getPoseListPropertyDefinitions(sourceNode), [&](const auto* definition) {
             const auto* value = sourceNode.entity().property(definition->key);
             return value && kdl::ranges::contains(kdl::str_split(*value, " "), *name);
           });
}

namespace
{

const PropertyValueTypes::LinkSource* linkSource(const PropertyDefinition& definition)
{
  return std::get_if<PropertyValueTypes::LinkSource>(&definition.valueType);
}

const PropertyDefinition* gridStartDefinition(const EntityNodeBase& entityNode)
{
  const auto definitions = getPoseListPropertyDefinitions(entityNode);
  const auto it = std::ranges::find_if(
    definitions, [](const auto* definition) { return !linkSource(*definition)->list; });
  return it != definitions.end() ? *it : nullptr;
}

} // namespace

std::string gridStartKey(const EntityNodeBase& entityNode)
{
  const auto* definition = gridStartDefinition(entityNode);
  return definition ? definition->key : std::string{};
}

bool hasGrid(const EntityNodeBase& entityNode, const EntityLinkManager& entityLinkManager)
{
  const auto key = gridStartKey(entityNode);
  return !key.empty() && !listedPoses(entityNode, entityLinkManager, key).empty();
}

std::string gridNodeClassname(const EntityNodeBase& entityNode)
{
  const auto* definition = gridStartDefinition(entityNode);
  return definition ? linkSource(*definition)->targetClasses : std::string{};
}

std::string gridWaypointClassname(const EntityNodeBase& entityNode)
{
  for (const auto* definition : getPoseListPropertyDefinitions(entityNode))
  {
    if (linkSource(*definition)->list)
    {
      return linkSource(*definition)->targetClasses;
    }
  }
  return {};
}

std::string gridLinkKey(const EntityNodeBase& from, const bool twoWay)
{
  for (const auto* definition :
       getLinkSourcePropertyDefinitions(from.entity().definition()))
  {
    const auto* source = linkSource(*definition);
    if (source->list && !source->poses && source->twoWay == twoWay)
    {
      return definition->key;
    }
  }
  return {};
}

bool isTwoWayLink(const EntityNodeBase& sourceNode, const EntityNodeBase& targetNode)
{
  const auto* name = targetNode.entity().property(EntityPropertyKeys::Targetname);
  return name
         && std::ranges::any_of(
           getLinkSourcePropertyDefinitions(sourceNode.entity().definition()),
           [&](const auto* definition) {
             const auto* linkSource =
               std::get_if<PropertyValueTypes::LinkSource>(&definition->valueType);
             const auto* value = sourceNode.entity().property(definition->key);
             return linkSource && linkSource->twoWay && value
                    && kdl::ranges::contains(kdl::str_split(*value, " "), *name);
           });
}

bool isPose(const EntityNodeBase& node, const EntityLinkManager& entityLinkManager)
{
  return !poseOwners(node, entityLinkManager).empty();
}

std::vector<EntityNodeBase*> poseOwners(
  const EntityNodeBase& node, const EntityLinkManager& entityLinkManager)
{
  auto result = std::vector<EntityNodeBase*>{};
  for (const auto& linkEnd :
       entityLinkManager.linksTo(node) | std::views::values | std::views::join)
  {
    if (isPoseLink(*linkEnd.node, node) && !kdl::ranges::contains(result, linkEnd.node))
    {
      result.push_back(linkEnd.node);
    }
  }
  return result;
}

namespace
{

// Whether the entity names this pose only in pose lists, not in a single pose.
bool isLinkListPose(const EntityNodeBase& entityNode, const EntityNodeBase& pose)
{
  const auto* name = pose.entity().property(EntityPropertyKeys::Targetname);
  return name
         && std::ranges::none_of(
           getPoseListPropertyDefinitions(entityNode), [&](const auto* definition) {
             const auto* linkSource =
               std::get_if<PropertyValueTypes::LinkSource>(&definition->valueType);
             const auto* value = entityNode.entity().property(definition->key);
             return !linkSource->list && value && *value == *name;
           });
}

// Entities of the given classes reachable from start, following the links of point
// entities (and two-way links backwards), in breadth-first order.
std::vector<const EntityNodeBase*> reachableOfClass(
  const EntityNodeBase& start,
  const std::vector<std::string>& classnames,
  const EntityLinkManager& entityLinkManager)
{
  auto visited = std::vector<const EntityNodeBase*>{&start};
  auto result = std::vector<const EntityNodeBase*>{};
  for (size_t i = 0; i < visited.size(); ++i)
  {
    const auto* node = visited[i];
    const auto visit = [&](const EntityNodeBase* next) {
      if (!next->hasChildren() && !kdl::ranges::contains(visited, next))
      {
        visited.push_back(next);
        if (kdl::ranges::contains(classnames, next->entity().classname()))
        {
          result.push_back(next);
        }
      }
    };
    for (const auto& linkEnd :
         entityLinkManager.linksFrom(*node) | std::views::values | std::views::join)
    {
      visit(linkEnd.node);
    }
    for (const auto& linkEnd :
         entityLinkManager.linksTo(*node) | std::views::values | std::views::join)
    {
      if (isTwoWayLink(*linkEnd.node, *node))
      {
        visit(linkEnd.node);
      }
    }
  }
  return result;
}

} // namespace

std::vector<std::pair<const EntityNodeBase*, vm::mat4x4d>> poseOffsets(
  const EntityNode& entityNode, const EntityLinkManager& entityLinkManager)
{
  auto lists = std::vector<std::vector<EntityNodeBase*>>{};
  for (const auto* definition : getPoseListPropertyDefinitions(entityNode))
  {
    if (auto poses = listedPoses(entityNode, entityLinkManager, definition->key);
        !poses.empty())
    {
      lists.push_back(std::move(poses));
    }
  }

  const auto toFrame = vm::invert(entityFrame(entityNode));
  if (lists.empty() || !toFrame)
  {
    return {};
  }

  auto result = std::vector<std::pair<const EntityNodeBase*, vm::mat4x4d>>{};
  for (const auto& poses : lists)
  {
    for (const auto* pose : poses)
    {
      result.emplace_back(pose, poseTransform(*pose) * *toFrame);
    }

    // A single pose (`target_pose`) starts a grid: also every entity of its class
    // reachable from it through the links of point entities.
    if (poses.size() == 1 && !isLinkListPose(entityNode, *poses.front()))
    {
      const auto classnames = std::vector<std::string>{
        poses.front()->entity().classname(), gridWaypointClassname(entityNode)};
      for (const auto* node :
           reachableOfClass(*poses.front(), classnames, entityLinkManager))
      {
        result.emplace_back(node, poseTransform(*node) * *toFrame);
      }
    }
  }
  return result;
}

} // namespace tb::mdl
