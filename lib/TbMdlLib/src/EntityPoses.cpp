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
  return std::ranges::any_of(
    entityLinkManager.linksTo(node) | std::views::values | std::views::join,
    [&](const auto& linkEnd) { return isPoseLink(*linkEnd.node, node); });
}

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

  // The entity starts at the first pose of its first list.
  const auto toStart = poseTransform(*lists.front().front()) * *toFrame;

  auto result = std::vector<std::pair<const EntityNodeBase*, vm::mat4x4d>>{};
  for (const auto& poses : lists)
  {
    if (const auto toFirst = vm::invert(poseTransform(*poses.front())))
    {
      for (const auto* pose : poses)
      {
        result.emplace_back(pose, poseTransform(*pose) * *toFirst * toStart);
      }
    }
  }
  return result;
}

} // namespace tb::mdl
