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

#include "gl/Vertex.h"
#include "mdl/EntityDefinitionManager.h"
#include "mdl/EntityNode.h"
#include "mdl/Map.h"
#include "mdl/MapFixture.h"
#include "mdl/Map_Nodes.h"
#include "mdl/PropertyDefinition.h"
#include "render/LightConeRenderer.h"

#include "vm/vec.h"

#include <memory>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace tb::render
{

TEST_CASE("LightConeRenderer")
{
  using namespace mdl::EntityPropertyKeys;

  auto fixture = mdl::MapFixture{};
  auto& map = fixture.create();

  map.entityDefinitionManager().setDefinitions(
    {{"light_spot",
      {},
      {},
      {
        {"angles", mdl::PropertyValueTypes::String{}, {}, {}},
        {"spot_range", mdl::PropertyValueTypes::Float{10.0f}, {}, {}},
        {"spot_angle", mdl::PropertyValueTypes::Float{45.0f}, {}, {}},
      }},
     {"light_omni",
      {},
      {},
      {
        {"omni_range", mdl::PropertyValueTypes::Float{5.0f}, {}, {}},
      }},
     {"light_point", {}, {}, {}}});

  const auto add = [&](mdl::Entity entity) {
    mdl::addNode(
      map,
      mdl::parentForNodes(map),
      std::make_unique<mdl::EntityNode>(std::move(entity)));
  };

  // The last line of a cone runs from the apex to the center of its base.
  const auto axisEnd = [&]() {
    auto renderer = LightConeRenderer{map};
    const auto lines = renderer.getLinks();
    REQUIRE(lines.size() >= 2);
    return gl::getVertexComponent<0>(lines.back());
  };

  SECTION("Ignores entities that are not lights")
  {
    add(mdl::Entity{{{Classname, "light_point"}, {Origin, "0 0 0"}}});
    CHECK(LightConeRenderer{map}.getLinks().empty());
  }

  SECTION("Points along +X by default, range in meters at 32 units each")
  {
    add(
      mdl::Entity{
        {{Classname, "light_spot"},
         {Origin, "0 0 0"},
         {"spot_range", "1"},
         {"spot_angle", "60"}}});
    CHECK(vm::is_equal(axisEnd(), vm::vec3f{16, 0, 0}, 0.001f));
  }

  SECTION("Omni lights draw a sphere of their range")
  {
    add(mdl::Entity{{{Classname, "light_omni"}, {Origin, "0 0 0"}, {"omni_range", "1"}}});
    const auto lines = LightConeRenderer{map}.getLinks();
    REQUIRE(!lines.empty());
    for (const auto& line : lines)
    {
      CHECK(vm::length(gl::getVertexComponent<0>(line)) == Catch::Approx(32.0f));
    }
  }

  SECTION("Positive pitch points down, like the game")
  {
    add(
      mdl::Entity{
        {{Classname, "light_spot"},
         {Origin, "0 0 0"},
         {"angles", "90 0 0"},
         {"spot_range", "1"},
         {"spot_angle", "60"}}});
    CHECK(vm::is_equal(axisEnd(), vm::vec3f{0, 0, -16}, 0.001f));
  }
}

} // namespace tb::render
