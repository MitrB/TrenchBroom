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

#include "base/Color.h"
#include "base/Macros.h"
#include "render/LinkRenderer.h"

#include <vector>

namespace tb
{
namespace mdl
{
class Map;
}

namespace render
{

// Draws each brush entity's path through its poses, in order, and a box at each pose,
// on top of all geometry. For the selected entity
// (or the entity of a selected pose) it also draws wireframe ghosts at its poses, using
// mdl::poseOffsets(), and numbers the poses. A selected pose's ghost is highlighted.
class PoseGhostRenderer : public LinkRenderer
{
  mdl::Map& m_map;
  Color m_defaultColor = RgbaF{0.4f, 0.6f, 1.0f, 0.6f};
  Color m_selectedColor = RgbaF{0.6f, 0.9f, 1.0f, 1.0f};

public:
  explicit PoseGhostRenderer(mdl::Map& map);

  void renderLabels(RenderContext& renderContext, RenderBatch& renderBatch);

  // Exposed for testing.
  std::vector<LinkRenderer::LineVertex> getLinks() override;

  deleteCopy(PoseGhostRenderer);
};

} // namespace render
} // namespace tb
