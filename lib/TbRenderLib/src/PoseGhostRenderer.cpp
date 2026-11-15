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

#include "render/PoseGhostRenderer.h"

#include "mdl/Brush.h"
#include "mdl/BrushNode.h"
#include "mdl/EditorContext.h"
#include "mdl/Entity.h"
#include "mdl/EntityLinkManager.h"
#include "mdl/EntityNode.h"
#include "mdl/EntityPoses.h"
#include "mdl/GroupNode.h"
#include "mdl/LayerNode.h"
#include "mdl/Map.h"
#include "mdl/PatchNode.h"
#include "mdl/PropertyDefinition.h"
#include "mdl/WorldNode.h"
#include "render/RenderService.h"

#include "kd/overload.h"

#include <algorithm>
#include <string>

namespace tb::render
{

namespace
{

template <typename F>
void forEachVisibleEntity(const mdl::Map& map, const F& f)
{
  map.worldNode().accept(kdl::overload(
    [](auto&& thisLambda, const mdl::WorldNode& worldNode) {
      worldNode.visitChildren(thisLambda);
    },
    [](auto&& thisLambda, const mdl::LayerNode& layerNode) {
      layerNode.visitChildren(thisLambda);
    },
    [](auto&& thisLambda, const mdl::GroupNode& groupNode) {
      groupNode.visitChildren(thisLambda);
    },
    [&](const mdl::EntityNode& entityNode) {
      if (map.editorContext().visible(entityNode) && entityNode.hasChildren())
      {
        f(entityNode);
      }
    },
    [](const mdl::BrushNode&) {},
    [](const mdl::PatchNode&) {}));
}

// The entity's pose lists, in order.
std::vector<std::vector<mdl::EntityNodeBase*>> poseLists(
  const mdl::EntityNode& entityNode, const mdl::EntityLinkManager& entityLinkManager)
{
  auto result = std::vector<std::vector<mdl::EntityNodeBase*>>{};
  for (const auto* definition : mdl::getPoseListPropertyDefinitions(entityNode))
  {
    result.push_back(mdl::listedPoses(entityNode, entityLinkManager, definition->key));
  }
  return result;
}

// Ghosts and numbers show for the selected entity, or when one of its poses is selected.
bool posesSelected(
  const mdl::EntityNode& entityNode,
  const std::vector<std::vector<mdl::EntityNodeBase*>>& lists)
{
  return entityNode.selected() || entityNode.descendantSelected()
         || std::ranges::any_of(lists, [](const auto& poses) {
              return std::ranges::any_of(
                poses, [](const auto* pose) { return pose->selected(); });
            });
}

void addLines(
  const mdl::EntityNode& entityNode,
  const mdl::EntityLinkManager& entityLinkManager,
  const Color& defaultColor,
  const Color& selectedColor,
  std::vector<LinkRenderer::LineVertex>& lines)
{
  const auto lists = poseLists(entityNode, entityLinkManager);
  const auto selected = posesSelected(entityNode, lists);

  // The path through the poses, in order.
  const auto pathColor = (selected ? selectedColor : defaultColor).to<RgbaF>().toVec();
  for (const auto& poses : lists)
  {
    for (size_t i = 1; i < poses.size(); ++i)
    {
      lines.emplace_back(vm::vec3f{poses[i - 1]->entity().origin()}, pathColor);
      lines.emplace_back(vm::vec3f{poses[i]->entity().origin()}, pathColor);
    }
  }

  // The poses themselves, so they show through walls like the path.
  for (const auto& poses : lists)
  {
    for (const auto* pose : poses)
    {
      const auto color =
        (pose->selected() ? selectedColor : defaultColor).to<RgbaF>().toVec();
      pose->logicalBounds().for_each_edge([&](const auto& v1, const auto& v2) {
        lines.emplace_back(vm::vec3f{v1}, color);
        lines.emplace_back(vm::vec3f{v2}, color);
      });
    }
  }

  if (!selected)
  {
    return;
  }

  for (const auto& [pose, transform] : mdl::poseOffsets(entityNode, entityLinkManager))
  {
    // The entity itself already shows the pose it is at.
    if (vm::is_equal(transform, vm::mat4x4d::identity(), 0.001))
    {
      continue;
    }

    const auto color =
      (pose->selected() ? selectedColor : defaultColor).to<RgbaF>().toVec();
    entityNode.visitChildren(kdl::overload(
      [&](const mdl::BrushNode& brushNode) {
        for (const auto* edge : brushNode.brush().edges())
        {
          lines.emplace_back(
            vm::vec3f{transform * edge->firstVertex()->position()}, color);
          lines.emplace_back(
            vm::vec3f{transform * edge->secondVertex()->position()}, color);
        }
      },
      [](const mdl::WorldNode&) {},
      [](const mdl::LayerNode&) {},
      [](const mdl::GroupNode&) {},
      [](const mdl::EntityNode&) {},
      [](const mdl::PatchNode&) {}));
  }
}

} // namespace

PoseGhostRenderer::PoseGhostRenderer(mdl::Map& map)
  : LinkRenderer{/* alwaysOnTop = */ true, /* drawArrows = */ false}
  , m_map{map}
{
}

void PoseGhostRenderer::renderLabels(
  RenderContext& renderContext, RenderBatch& renderBatch)
{
  auto renderService = RenderService{renderContext, renderBatch};
  renderService.setForegroundColor(m_selectedColor);
  renderService.setBackgroundColor(Color{RgbaF{0.0f, 0.0f, 0.0f, 0.6f}});
  renderService.setShowOccludedObjects();

  forEachVisibleEntity(m_map, [&](const mdl::EntityNode& entityNode) {
    const auto lists = poseLists(entityNode, m_map.entityLinkManager());
    if (!posesSelected(entityNode, lists))
    {
      return;
    }
    for (const auto& poses : lists)
    {
      for (size_t i = 0; i < poses.size(); ++i)
      {
        renderService.renderString(
          std::to_string(i + 1),
          vm::vec3f{poses[i]->entity().origin() + vm::vec3d{0, 0, 12}});
      }
    }
  });
}

std::vector<LinkRenderer::LineVertex> PoseGhostRenderer::getLinks()
{
  auto lines = std::vector<LinkRenderer::LineVertex>{};
  forEachVisibleEntity(m_map, [&](const mdl::EntityNode& entityNode) {
    addLines(
      entityNode, m_map.entityLinkManager(), m_defaultColor, m_selectedColor, lines);
  });
  return lines;
}

} // namespace tb::render
