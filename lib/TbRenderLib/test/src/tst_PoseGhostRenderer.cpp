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
#include "mdl/Brush.h"
#include "mdl/BrushNode.h"
#include "mdl/Entity.h"
#include "mdl/EntityDefinitionManager.h"
#include "mdl/EntityNode.h"
#include "mdl/EntityPoses.h"
#include "mdl/Map.h"
#include "mdl/MapFixture.h"
#include "mdl/Map_Entities.h"
#include "mdl/Map_Nodes.h"
#include "mdl/Map_Selection.h"
#include "mdl/PropertyDefinition.h"
#include "mdl/TestFactory.h"
#include "render/PoseGhostRenderer.h"

#include "kd/vector_utils.h"

#include "vm/mat_ext.h"
#include "vm/vec.h"

#include <memory>

#include <catch2/catch_test_macros.hpp>

namespace tb::render
{

TEST_CASE("PoseGhostRenderer")
{
  using namespace mdl::EntityPropertyKeys;

  auto fixture = mdl::MapFixture{};
  auto& map = fixture.create();

  constexpr auto platformClassname = "platform_definition";
  constexpr auto poseClassname = "pose_definition";
  const auto PosesKey = std::string{"poses"};

  map.entityDefinitionManager().setDefinitions(
    {{platformClassname,
      {},
      {},
      {
        {Targetname, mdl::PropertyValueTypes::LinkTarget{}, {}, {}},
        {PosesKey, mdl::PropertyValueTypes::LinkSource{true, true}, {}, {}},
      }},
     {"button_definition",
      {},
      {},
      {
        {"target_platforms", mdl::PropertyValueTypes::LinkSource{true, false}, {}, {}},
      }},
     {poseClassname,
      {},
      {},
      {
        {Targetname, mdl::PropertyValueTypes::LinkTarget{}, {}, {}},
        {"angles", mdl::PropertyValueTypes::String{}, {}, {}},
      }}});

  auto* platform = mdl::addNode(
    map,
    mdl::parentForNodes(map),
    std::make_unique<mdl::EntityNode>(mdl::Entity{{
      {Classname, platformClassname},
      {PosesKey, "p0 p1"},
      {Origin, "16 0 0"}, // built at p0
    }}));
  auto* brushNode =
    static_cast<mdl::BrushNode*>(mdl::addNode(map, *platform, mdl::createBrushNode(map)));
  auto* p0 = mdl::addNode(
    map,
    mdl::parentForNodes(map),
    std::make_unique<mdl::EntityNode>(mdl::Entity{{
      {Classname, poseClassname},
      {Targetname, "p0"},
      {Origin, "16 0 0"},
    }}));
  auto* p1 = mdl::addNode(
    map,
    mdl::parentForNodes(map),
    std::make_unique<mdl::EntityNode>(mdl::Entity{{
      {Classname, poseClassname},
      {Targetname, "p1"},
      {Origin, "116 0 0"},
      {"angles", "0 90 0"},
    }}));

  auto renderer = PoseGhostRenderer{map};

  const auto boxEdges = [](const mdl::Node* pose) {
    auto result = std::vector<vm::vec3f>{};
    pose->logicalBounds().for_each_edge([&](const auto& v1, const auto& v2) {
      result.emplace_back(v1);
      result.emplace_back(v2);
    });
    return result;
  };

  // The path p0 -> p1 and a box at each pose, drawn whether or not anything is
  // selected.
  auto path = std::vector<vm::vec3f>{{16, 0, 0}, {116, 0, 0}};
  kdl::vec_append(path, boxEdges(p0));
  kdl::vec_append(path, boxEdges(p1));

  CHECK(mdl::isPose(*p0, map.entityLinkManager()));
  CHECK_FALSE(mdl::isPose(*platform, map.entityLinkManager()));

  SECTION("Draws only the path and poses unless the platform or a pose is selected")
  {
    const auto lines = renderer.getLinks();
    REQUIRE(lines.size() == path.size());
    for (size_t i = 0; i < lines.size(); ++i)
    {
      CHECK(gl::getVertexComponent<0>(lines[i]) == path[i]);
    }
  }

  SECTION("Draws the brushes moved and turned to each pose it isn't at")
  {
    mdl::selectNodes(map, {brushNode});

    // p1 is p0 moved by 100 and turned 90 degrees about p0's origin.
    const auto transform = vm::translation_matrix(vm::vec3d{116, 0, 0})
                           * vm::rotation_matrix(0.0, 0.0, vm::to_radians(90.0))
                           * vm::translation_matrix(vm::vec3d{-16, 0, 0});

    auto expected = path;
    for (const auto* edge : brushNode->brush().edges())
    {
      expected.emplace_back(transform * edge->firstVertex()->position());
      expected.emplace_back(transform * edge->secondVertex()->position());
    }

    const auto lines = renderer.getLinks();
    REQUIRE(lines.size() == expected.size());
    for (size_t i = 0; i < lines.size(); ++i)
    {
      CHECK(vm::is_equal(gl::getVertexComponent<0>(lines[i]), expected[i], 0.001f));
    }
  }

  SECTION("An entity that only links to the platform is not a pose")
  {
    mdl::selectNodes(map, {platform});
    REQUIRE(mdl::setEntityProperty(map, Targetname, "platform"));
    const auto before = renderer.getLinks().size();

    auto* button = mdl::addNode(
      map,
      mdl::parentForNodes(map),
      std::make_unique<mdl::EntityNode>(mdl::Entity{{
        {Classname, "button_definition"},
        {"target_platforms", "platform"},
        {Origin, "500 0 0"},
      }}));
    renderer.invalidate();

    CHECK_FALSE(mdl::isPose(*button, map.entityLinkManager()));
    CHECK(renderer.getLinks().size() == before);
  }

  SECTION("A single pose draws only its box")
  {
    mdl::selectNodes(map, {platform});
    REQUIRE(mdl::setEntityProperty(map, PosesKey, "p0"));
    CHECK(renderer.getLinks().size() == boxEdges(p0).size());
  }
}

} // namespace tb::render
