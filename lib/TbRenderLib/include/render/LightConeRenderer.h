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

#include "base/Macros.h"
#include "render/LinkRenderer.h"

#include <vector>

namespace tb
{
namespace mdl
{
class Entity;
class Map;
} // namespace mdl

namespace render
{

// Draws a wireframe cone for each point entity whose definition has `spot_angle` (the
// DBYTM light_spot), pointing along its rotation, and a wireframe sphere for each with
// `omni_range` (light_omni), in its `light_color`. Range keys are in Godot meters.
class LightConeRenderer : public LinkRenderer
{
  mdl::Map& m_map;

public:
  explicit LightConeRenderer(mdl::Map& map);

  // Exposed for testing.
  std::vector<LinkRenderer::LineVertex> getLinks() override;

  deleteCopy(LightConeRenderer);
};

// Exposed for testing: appends the cone or sphere lines of one entity, if it is a light.
void addLightConeLines(
  const mdl::Entity& entity, bool selected, std::vector<LinkRenderer::LineVertex>& lines);

} // namespace render
} // namespace tb
