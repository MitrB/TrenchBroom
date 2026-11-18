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

#include "render/LightConeRenderer.h"

#include "mdl/BrushNode.h"
#include "mdl/EditorContext.h"
#include "mdl/Entity.h"
#include "mdl/EntityColorPropertyValue.h"
#include "mdl/EntityDefinition.h"
#include "mdl/EntityNode.h"
#include "mdl/EntityRotation.h"
#include "mdl/GroupNode.h"
#include "mdl/LayerNode.h"
#include "mdl/Map.h"
#include "mdl/PatchNode.h"
#include "mdl/PropertyDefinition.h"
#include "mdl/WorldNode.h"

#include "kd/overload.h"
#include "kd/result.h"
#include "kd/string_utils.h"

#include "vm/mat.h"
#include "vm/scalar.h"
#include "vm/vec.h"

#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <string>

namespace tb::render
{

namespace
{

// shortcut: func_godot's default inverse_scale_factor (map units per meter) is
// hardcoded; read it from the game config if the project ever changes it.
constexpr auto UnitsPerMeter = 32.0;
constexpr auto Segments = 24;

// The entity's value for key, else the definition's default.
std::optional<std::string> propertyOrDefault(
  const mdl::Entity& entity, const std::string& key)
{
  if (const auto* value = entity.property(key))
  {
    return *value;
  }
  if (const auto* definition = mdl::getPropertyDefinition(entity.definition(), key))
  {
    return mdl::PropertyDefinition::defaultValue(*definition);
  }
  return std::nullopt;
}

double number(const mdl::Entity& entity, const std::string& key, const double fallback)
{
  const auto value = propertyOrDefault(entity, key);
  return value ? kdl::str_to_double(*value).value_or(fallback) : fallback;
}

RgbF lightColor(const mdl::Entity& entity)
{
  const auto value = propertyOrDefault(entity, "light_color");
  return value
           ? mdl::parseEntityColorPropertyValue(
               entity.definition(), "light_color", *value)
               | kdl::transform([](const auto& c) { return c.color.template to<RgbF>(); })
               | kdl::value_or(RgbF{1.0f, 1.0f, 1.0f})
           : RgbF{1.0f, 1.0f, 1.0f};
}

} // namespace

void addLightConeLines(
  const mdl::Entity& entity,
  const bool selected,
  std::vector<LinkRenderer::LineVertex>& lines)
{
  if (mdl::getPropertyDefinition(entity.definition(), "omni_range"))
  {
    // Omni light: three great circles of its range sphere.
    const auto radius = number(entity, "omni_range", 5.0) * UnitsPerMeter;
    const auto color = RgbaF{lightColor(entity), selected ? 1.0f : 0.4f}.toVec();
    const auto center = entity.origin();
    const auto axes =
      std::array{vm::vec3d{1, 0, 0}, vm::vec3d{0, 1, 0}, vm::vec3d{0, 0, 1}};
    for (size_t c = 0; c < 3; ++c)
    {
      const auto point = [&](const int i) {
        const auto a = 2.0 * std::numbers::pi * double(i) / double(Segments);
        return center
               + (axes[c] * std::cos(a) + axes[(c + 1) % 3] * std::sin(a)) * radius;
      };
      for (int i = 0; i < Segments; ++i)
      {
        lines.emplace_back(vm::vec3f{point(i)}, color);
        lines.emplace_back(vm::vec3f{point(i + 1)}, color);
      }
    }
    return;
  }

  if (!mdl::getPropertyDefinition(entity.definition(), "spot_angle"))
  {
    return;
  }

  const auto range = number(entity, "spot_range", 10.0) * UnitsPerMeter;
  const auto angle = vm::to_radians(number(entity, "spot_angle", 45.0));
  const auto color = RgbaF{lightColor(entity), selected ? 1.0f : 0.4f}.toVec();

  // Same rule as TrenchBroom's entity models: +X rotated by the entity's angles.
  const auto rotation = mdl::entityRotation(entity);
  const auto apex = entity.origin();
  const auto forward = rotation * vm::vec3d{1, 0, 0};
  const auto side = rotation * vm::vec3d{0, 1, 0};
  const auto up = rotation * vm::vec3d{0, 0, 1};

  // Like Godot's gizmo: the cone ends on the sphere of radius range.
  const auto center = apex + forward * (range * std::cos(angle));
  const auto radius = range * std::sin(angle);
  const auto rim = [&](const int i) {
    const auto a = 2.0 * std::numbers::pi * double(i) / double(Segments);
    return center + (side * std::cos(a) + up * std::sin(a)) * radius;
  };

  for (int i = 0; i < Segments; ++i)
  {
    lines.emplace_back(vm::vec3f{rim(i)}, color);
    lines.emplace_back(vm::vec3f{rim(i + 1)}, color);
    if (i % (Segments / 4) == 0)
    {
      lines.emplace_back(vm::vec3f{apex}, color);
      lines.emplace_back(vm::vec3f{rim(i)}, color);
    }
  }
  lines.emplace_back(vm::vec3f{apex}, color);
  lines.emplace_back(vm::vec3f{center}, color);
}

LightConeRenderer::LightConeRenderer(mdl::Map& map)
  : LinkRenderer{/* alwaysOnTop = */ false, /* drawArrows = */ false}
  , m_map{map}
{
}

std::vector<LinkRenderer::LineVertex> LightConeRenderer::getLinks()
{
  auto lines = std::vector<LinkRenderer::LineVertex>{};
  m_map.worldNode().accept(
    kdl::overload(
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
        if (m_map.editorContext().visible(entityNode))
        {
          addLightConeLines(entityNode.entity(), entityNode.selected(), lines);
        }
      },
      [](const mdl::BrushNode&) {},
      [](const mdl::PatchNode&) {}));
  return lines;
}

} // namespace tb::render
