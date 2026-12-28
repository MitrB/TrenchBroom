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
 along with TrenchBroom. If not, see <http:www.gnu.org/licenses/>.
 */

#include "mdl/CatchConfig.h"
#include "mdl/EditorContext.h"
#include "mdl/Entity.h"
#include "mdl/EntityDefinitionManager.h"
#include "mdl/EntityLinkManager.h"
#include "mdl/EntityNode.h"
#include "mdl/EntityPoses.h"
#include "mdl/Group.h"
#include "mdl/GroupNode.h"
#include "mdl/Map.h"
#include "mdl/MapFixture.h"
#include "mdl/Map_Brushes.h"
#include "mdl/Map_CopyPaste.h"
#include "mdl/Map_Entities.h"
#include "mdl/Map_Geometry.h"
#include "mdl/Map_Groups.h"
#include "mdl/Map_Nodes.h"
#include "mdl/Map_Selection.h"
#include "mdl/TagMatcher.h"
#include "mdl/TestFactory.h"

#include "kd/ranges/to.h"
#include "kd/vector_utils.h"

#include "vm/mat_ext.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_predicate.hpp>
#include <catch2/matchers/catch_matchers_quantifiers.hpp>

namespace tb::mdl
{
using namespace Catch::Matchers;

TEST_CASE("Map_EntityLinks")
{
  using namespace EntityPropertyKeys;

  auto fixture = MapFixture{};
  auto& map = fixture.create();

  constexpr auto sourceClassname = "source_definition";
  constexpr auto targetClassname = "target_definition";

  map.entityDefinitionManager().setDefinitions(
    {{sourceClassname,
      {},
      {},
      {
        {Target, PropertyValueTypes::LinkSource{}, {}, {}},
      }},
     {targetClassname,
      {},
      {},
      {
        {Targetname, PropertyValueTypes::LinkTarget{}, {}, {}},
      }}});

  SECTION("Adding nodes adds their links")
  {
    auto sourceNodePtr = std::make_unique<EntityNode>(Entity{{
      {Classname, sourceClassname},
      {Target, "some_value"},
    }});
    auto* sourceNode = sourceNodePtr.get();

    auto targetNodePtr = std::make_unique<EntityNode>(Entity{{
      {Classname, targetClassname},
      {Targetname, "some_value"},
    }});
    auto* targetNode = targetNodePtr.get();

    addNodes(
      map,
      parentForNodes(map),
      kdl::vec_from<std::unique_ptr<Node>>(
        std::move(sourceNodePtr), std::move(targetNodePtr)));
    CHECK(map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
  }

  SECTION("Removing nodes removes their links")
  {
    auto sourceNodePtr = std::make_unique<EntityNode>(Entity{{
      {Classname, sourceClassname},
      {Target, "some_value"},
    }});
    auto* sourceNode = sourceNodePtr.get();

    auto targetNodePtr = std::make_unique<EntityNode>(Entity{{
      {Classname, targetClassname},
      {Targetname, "some_value"},
    }});
    auto* targetNode = targetNodePtr.get();

    addNodes(
      map,
      parentForNodes(map),
      kdl::vec_from<std::unique_ptr<Node>>(
        std::move(sourceNodePtr), std::move(targetNodePtr)));
    REQUIRE(map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));

    SECTION("Remove source node")
    {
      removeNodes(map, {sourceNode});
      CHECK(!map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
    }

    SECTION("Remove target node")
    {
      removeNodes(map, {targetNode});
      CHECK(!map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
    }
  }

  SECTION("Changing classname updates links")
  {
    SECTION("When the entities are already linked")
    {
      auto sourceNodePtr = std::make_unique<EntityNode>(Entity{{
        {Classname, sourceClassname},
        {Target, "some_value"},
      }});
      auto* sourceNode = sourceNodePtr.get();

      auto targetNodePtr = std::make_unique<EntityNode>(Entity{{
        {Classname, targetClassname},
        {Targetname, "some_value"},
      }});
      auto* targetNode = targetNodePtr.get();

      addNodes(
        map,
        parentForNodes(map),
        kdl::vec_from<std::unique_ptr<Node>>(
          std::move(sourceNodePtr), std::move(targetNodePtr)));
      REQUIRE(map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));

      SECTION("Change source classname")
      {
        selectNodes(map, {sourceNode});
        setEntityProperty(map, Classname, "some_other_class");
        CHECK(!map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
      }

      SECTION("Remove source classname")
      {
        selectNodes(map, {sourceNode});
        removeEntityProperty(map, Classname);
        CHECK(!map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
      }

      SECTION("Change target classname")
      {
        selectNodes(map, {targetNode});
        setEntityProperty(map, Classname, "some_other_class");
        CHECK(!map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
      }

      SECTION("Remove target classname")
      {
        selectNodes(map, {targetNode});
        removeEntityProperty(map, Classname);
        CHECK(!map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
      }
    }

    SECTION("When the entities are not linked")
    {
      auto sourceNodePtr = std::make_unique<EntityNode>(Entity{{
        {Classname, "some_other_class"},
        {Target, "some_value"},
      }});
      auto* sourceNode = sourceNodePtr.get();

      auto targetNodePtr = std::make_unique<EntityNode>(Entity{{
        {Classname, "yet_anotehr_class"},
        {Targetname, "some_value"},
      }});
      auto* targetNode = targetNodePtr.get();

      addNodes(
        map,
        parentForNodes(map),
        kdl::vec_from<std::unique_ptr<Node>>(
          std::move(sourceNodePtr), std::move(targetNodePtr)));
      REQUIRE(!map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));

      SECTION("Change source classname, then target classname")
      {
        selectNodes(map, {sourceNode});
        setEntityProperty(map, Classname, sourceClassname);
        CHECK(!map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));

        deselectAll(map);
        selectNodes(map, {targetNode});
        setEntityProperty(map, Classname, targetClassname);
        CHECK(map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
      }

      SECTION("Change target classname, then source classname")
      {
        selectNodes(map, {targetNode});
        setEntityProperty(map, Classname, targetClassname);
        CHECK(!map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));

        deselectAll(map);
        selectNodes(map, {sourceNode});
        setEntityProperty(map, Classname, sourceClassname);
        CHECK(map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
      }
    }
  }

  SECTION("Setting properties updates links")
  {
    auto sourceNodePtr = std::make_unique<EntityNode>(Entity{{
      {Classname, sourceClassname},
    }});
    auto* sourceNode = sourceNodePtr.get();
    auto targetNodePtr = std::make_unique<EntityNode>(Entity{{
      {Classname, targetClassname},
    }});
    auto* targetNode = targetNodePtr.get();

    addNodes(
      map,
      parentForNodes(map),
      kdl::vec_from<std::unique_ptr<Node>>(
        std::move(sourceNodePtr), std::move(targetNodePtr)));
    REQUIRE(!map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));

    SECTION("First set target, then targetname")
    {
      selectNodes(map, {sourceNode});
      setEntityProperty(map, Target, "some_target");
      CHECK(!map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));

      deselectAll(map);
      selectNodes(map, {targetNode});
      setEntityProperty(map, Targetname, "some_target");
      CHECK(map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
    }

    SECTION("First set targetname, then target")
    {
      selectNodes(map, {targetNode});
      setEntityProperty(map, Targetname, "some_target");
      CHECK(!map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));

      deselectAll(map);
      selectNodes(map, {sourceNode});
      setEntityProperty(map, Target, "some_target");
      CHECK(map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
    }
  }

  SECTION("Unsetting properties removes links")
  {
    auto sourceNodePtr = std::make_unique<EntityNode>(Entity{{
      {Classname, sourceClassname},
      {Target, "some_value"},
    }});
    auto* sourceNode = sourceNodePtr.get();

    auto targetNodePtr = std::make_unique<EntityNode>(Entity{{
      {Classname, targetClassname},
      {Targetname, "some_value"},
    }});
    auto* targetNode = targetNodePtr.get();

    addNodes(
      map,
      parentForNodes(map),
      kdl::vec_from<std::unique_ptr<Node>>(
        std::move(sourceNodePtr), std::move(targetNodePtr)));
    REQUIRE(map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));

    SECTION("Unset target property")
    {
      selectNodes(map, {sourceNode});
      removeEntityProperty(map, Target);
      CHECK(!map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
    }

    SECTION("Unset targetname property")
    {
      selectNodes(map, {targetNode});
      removeEntityProperty(map, Targetname);
      CHECK(!map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
    }
  }

  SECTION("Grouped nodes")
  {
    auto sourceGroupNodePtr = std::make_unique<GroupNode>(mdl::Group{"source"});
    auto* sourceGroupNode = sourceGroupNodePtr.get();
    auto* sourceNode = &sourceGroupNode->addChild(std::make_unique<EntityNode>(Entity{{
      {Classname, sourceClassname},
      {Target, "some_value"},
    }}));

    auto targetNodePtr = std::make_unique<EntityNode>(Entity{{
      {Classname, targetClassname},
      {Targetname, "some_value"},
    }});
    auto* targetNode = targetNodePtr.get();

    addNodes(
      map,
      parentForNodes(map),
      kdl::vec_from<std::unique_ptr<Node>>(
        std::move(sourceGroupNodePtr), std::move(targetNodePtr)));

    SECTION("Adding a grouped node adds links")
    {
      CHECK(map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
    }

    SECTION("Grouping a linked node retains links")
    {
      selectNodes(map, {targetNode});
      groupSelectedNodes(map, "target");
      CHECK(map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
    }

    SECTION("Creating a linked duplicate replicates links")
    {
      selectNodes(map, {sourceGroupNode});
      auto* linkedSourceGroupNode = createLinkedDuplicate(map);
      REQUIRE(linkedSourceGroupNode);
      REQUIRE(linkedSourceGroupNode->childCount() == 1);

      const auto* linkedSourceNode =
        dynamic_cast<EntityNode*>(linkedSourceGroupNode->children().front());
      REQUIRE(linkedSourceNode);

      CHECK(map.entityLinkManager().hasLink(*sourceNode, *targetNode, Target));
      CHECK(map.entityLinkManager().hasLink(*linkedSourceNode, *targetNode, Target));
    }
  }
}

TEST_CASE("Map_EntityLinks.toggleEntityLink")
{
  using namespace EntityPropertyKeys;

  auto fixture = MapFixture{};
  auto& map = fixture.create();

  constexpr auto sourceClassname = "source_definition";
  constexpr auto targetClassname = "target_definition";
  const auto ListKey = std::string{"targets"};

  map.entityDefinitionManager().setDefinitions(
    {{sourceClassname,
      {},
      {},
      {
        {Target, PropertyValueTypes::LinkSource{}, {}, {}},
        {ListKey, PropertyValueTypes::LinkSource{true}, {}, {}},
      }},
     {targetClassname,
      {},
      {},
      {
        {Targetname, PropertyValueTypes::LinkTarget{}, {}, {}},
      }}});

  auto sourceNodePtr = std::make_unique<EntityNode>(Entity{{
    {Classname, sourceClassname},
    {ListKey, "existing"},
  }});
  auto* sourceNode = sourceNodePtr.get();

  auto namedTargetPtr = std::make_unique<EntityNode>(Entity{{
    {Classname, targetClassname},
    {Targetname, "named"},
  }});
  auto* namedTarget = namedTargetPtr.get();

  auto unnamedTargetPtr = std::make_unique<EntityNode>(Entity{{
    {Classname, targetClassname},
  }});
  auto* unnamedTarget = unnamedTargetPtr.get();

  addNodes(
    map,
    parentForNodes(map),
    kdl::vec_from<std::unique_ptr<Node>>(
      std::move(sourceNodePtr), std::move(namedTargetPtr), std::move(unnamedTargetPtr)));

  const auto sources = std::vector<EntityNodeBase*>{sourceNode};
  const auto value = [&](const std::string& key) {
    const auto* v = sourceNode->entity().property(key);
    return v ? *v : std::string{};
  };

  SECTION("List property: link appends, unlink removes, one undo step each")
  {
    REQUIRE(toggleEntityLink(map, sources, *namedTarget, ListKey));
    CHECK(value(ListKey) == "existing named");
    CHECK(isEntityLinked(sources, *namedTarget, ListKey));
    CHECK(map.entityLinkManager().hasLink(*sourceNode, *namedTarget, ListKey));

    REQUIRE(toggleEntityLink(map, sources, *namedTarget, ListKey));
    CHECK(value(ListKey) == "existing");
    CHECK_FALSE(isEntityLinked(sources, *namedTarget, ListKey));

    map.undoCommand();
    CHECK(value(ListKey) == "existing named");
  }

  SECTION("Single property: link replaces the value")
  {
    REQUIRE(toggleEntityLink(map, sources, *namedTarget, Target));
    CHECK(value(Target) == "named");
  }

  SECTION("Unnamed target gets a unique name from its classname")
  {
    REQUIRE(toggleEntityLink(map, sources, *unnamedTarget, ListKey));
    const auto* name = unnamedTarget->entity().property(Targetname);
    REQUIRE(name);
    CHECK(*name == "target_definition_1");
    CHECK(value(ListKey) == "existing target_definition_1");

    // undo removes both the new name and the link
    map.undoCommand();
    CHECK(unnamedTarget->entity().property(Targetname) == nullptr);
    CHECK(value(ListKey) == "existing");
  }

  SECTION("One source, several targets: link all missing, then unlink all")
  {
    const auto targets = std::vector<EntityNodeBase*>{namedTarget, unnamedTarget};
    REQUIRE(toggleEntityLink(map, sources, *namedTarget, ListKey));
    REQUIRE(value(ListKey) == "existing named");

    REQUIRE(toggleEntityLinkTargets(map, *sourceNode, targets, ListKey));
    CHECK(value(ListKey) == "existing named target_definition_1");

    REQUIRE(toggleEntityLinkTargets(map, *sourceNode, targets, ListKey));
    CHECK(value(ListKey) == "existing");

    // one undo step brings both links back
    map.undoCommand();
    CHECK(value(ListKey) == "existing named target_definition_1");
  }
}

TEST_CASE("Map_EntityLinks.poses")
{
  using namespace EntityPropertyKeys;

  auto fixture = MapFixture{};
  auto& map = fixture.create();

  constexpr auto platformClassname = "platform_definition";
  constexpr auto poseClass = "pose_definition";
  const auto PosesKey = std::string{"poses"};
  const auto StopsKey = std::string{"stops"};
  const auto StartKey = std::string{"start"};
  const auto InputsKey = std::string{"inputs"};
  const auto LinksKey = std::string{"links"};
  constexpr auto waypointClass = "waypoint_definition";

  map.entityDefinitionManager().setDefinitions(
    {{platformClassname,
      {},
      {},
      {
        {Angles, PropertyValueTypes::String{}, {}, {}},
        {PosesKey, PropertyValueTypes::LinkSource{true, true, poseClass}, {}, {}},
        {StopsKey, PropertyValueTypes::LinkSource{true, true}, {}, {}},
        {StartKey, PropertyValueTypes::LinkSource{false, true, poseClass}, {}, {}},
        {InputsKey,
         PropertyValueTypes::LinkSource{
           .list = true, .targetClasses = "other_definition|waypoint_definition"},
         {},
         {}},
      }},
     {poseClass,
      {},
      {},
      {
        {Targetname, PropertyValueTypes::LinkTarget{}, {}, {}},
        {Angles, PropertyValueTypes::String{}, {}, {}},
        {LinksKey, PropertyValueTypes::LinkSource{.list = true, .twoWay = true}, {}, {}},
      },
      PointEntityDefinition{vm::bbox3d{8.0}, {}, {}}},
     {waypointClass,
      {},
      {},
      {
        {Targetname, PropertyValueTypes::LinkTarget{}, {}, {}},
        {LinksKey, PropertyValueTypes::LinkSource{.list = true, .twoWay = true}, {}, {}},
      },
      PointEntityDefinition{vm::bbox3d{8.0}, {}, {}}}});

  auto* platform = static_cast<EntityNode*>(addNode(
    map,
    parentForNodes(map),
    std::make_unique<EntityNode>(Entity{{{Classname, platformClassname}}})));
  addNode(map, *platform, createBrushNode(map));
  const auto center = platform->logicalBounds().center();

  SECTION("The first pose starts tracking the platform's frame")
  {
    auto* pose = createEntityPose(map, *platform, PosesKey);
    REQUIRE(pose);
    CHECK(*pose->entity().property(Targetname) == "pose_definition_1");
    CHECK(pose->entity().origin() == center);
    CHECK(*pose->entity().property(Angles) == "0 0 0");
    CHECK(*platform->entity().property(PosesKey) == "pose_definition_1");
    CHECK(platform->entity().origin() == center);
    CHECK(*platform->entity().property(Angles) == "0 0 0");
    CHECK(map.entityLinkManager().hasLink(*platform, *pose, PosesKey));

    // one undo step
    map.undoCommand();
    CHECK(platform->entity().property(PosesKey) == nullptr);
    CHECK_FALSE(platform->entity().hasProperty(Origin));
    CHECK(map.findNodes<EntityNode>("pose_definition_1").empty());
  }

  SECTION("Poses record where the platform is moved, and it can move back")
  {
    auto* first = createEntityPose(map, *platform, PosesKey);
    REQUIRE(first);

    const auto move = vm::translation_matrix(center + vm::vec3d{64, 0, 0})
                      * vm::rotation_matrix(0.0, 0.0, vm::to_radians(90.0))
                      * vm::translation_matrix(-center);
    selectNodes(map, platform->children() | kdl::ranges::to<std::vector>());
    REQUIRE(transformSelection(map, "Move", move));
    CHECK(vm::is_equal(platform->entity().origin(), center + vm::vec3d{64, 0, 0}, 0.001));

    auto* second = createEntityPose(map, *platform, PosesKey);
    REQUIRE(second);
    CHECK(*second->entity().property(Angles) == *platform->entity().property(Angles));
    CHECK(
      *platform->entity().property(PosesKey) == "pose_definition_1 pose_definition_2");

    // The platform is at the second pose; the first is where it was.
    const auto offsets = poseOffsets(*platform, map.entityLinkManager());
    REQUIRE(offsets.size() == 2);
    CHECK(offsets[0].first == first);
    CHECK(vm::is_equal(offsets[0].second, *vm::invert(move), 0.001));
    CHECK(offsets[1].first == second);
    CHECK(vm::is_equal(offsets[1].second, vm::mat4x4d::identity(), 0.001));

    REQUIRE(moveEntityToPose(map, *platform, *first));
    CHECK(vm::is_equal(platform->entity().origin(), center, 0.001));
    CHECK(vm::is_equal(platform->logicalBounds().center(), center, 0.001));
    CHECK(vm::is_equal(
      poseOffsets(*platform, map.entityLinkManager())[0].second,
      vm::mat4x4d::identity(),
      0.001));
  }

  SECTION("A start pose is replaced, and ghosts its whole grid")
  {
    auto* start = createEntityPose(map, *platform, StartKey);
    REQUIRE(start);
    auto* replaced = createEntityPose(map, *platform, StartKey);
    REQUIRE(replaced);
    CHECK(*platform->entity().property(StartKey) == "pose_definition_2");

    // pose_definition_2 -- waypoint -- far, all two-way links stored on one side
    auto* far = addNode(
      map,
      parentForNodes(map),
      std::make_unique<EntityNode>(Entity{{
        {Classname, poseClass},
        {Targetname, "far"},
        {Origin, "512 0 0"},
      }}));
    addNode(
      map,
      parentForNodes(map),
      std::make_unique<EntityNode>(Entity{{
        {Classname, waypointClass},
        {Targetname, "wp"},
        {LinksKey, "pose_definition_2 far"},
      }}));
    REQUIRE(far);

    const auto offsets = poseOffsets(*platform, map.entityLinkManager());
    REQUIRE(offsets.size() == 2);
    CHECK(offsets[0].first == replaced);
    CHECK(vm::is_equal(offsets[0].second, vm::mat4x4d::identity(), 0.001));
    CHECK(offsets[1].first == far);
    CHECK(vm::is_equal(
      offsets[1].second,
      vm::translation_matrix(vm::vec3d{512, 0, 0} - center),
      0.001));
  }

  SECTION("A grid is recorded from the platform")
  {
    auto* a = createGridVertex(map, *platform, poseClass, nullptr, true);
    REQUIRE(a);
    CHECK(*platform->entity().property(StartKey) == "pose_definition_1");
    CHECK(a->entity().origin() == center);

    const auto move = vm::translation_matrix(vm::vec3d{64, 0, 0});
    selectNodes(map, platform->children() | kdl::ranges::to<std::vector>());
    REQUIRE(transformSelection(map, "Move", move));

    auto* b = createGridVertex(map, *platform, poseClass, a, true);
    REQUIRE(b);
    CHECK(b->entity().origin() == center + vm::vec3d{64, 0, 0});
    CHECK(*a->entity().property(LinksKey) == "pose_definition_2");
    CHECK(*platform->entity().property(StartKey) == "pose_definition_1");
    CHECK(gridOwners(map, *b) == std::vector<EntityNode*>{platform});

    // no one-way link property on this class
    CHECK_FALSE(createGridVertex(map, *platform, poseClass, b, false));

    REQUIRE(moveEntityToPose(map, *platform, *a));
    CHECK(vm::is_equal(platform->entity().origin(), center, 0.001));
    REQUIRE(setGridStart(map, *platform, *b));
    CHECK(*platform->entity().property(StartKey) == "pose_definition_2");
    CHECK(vm::is_equal(platform->entity().origin(), center + vm::vec3d{64, 0, 0}, 0.001));

    // one undo step
    map.undoCommand();
    CHECK(*platform->entity().property(StartKey) == "pose_definition_1");
    CHECK(vm::is_equal(platform->entity().origin(), center, 0.001));
  }

  SECTION("Poses alone aren't a grid; a deleted start node can be replaced")
  {
    auto* pose = createEntityPose(map, *platform, PosesKey);
    REQUIRE(pose);
    CHECK_FALSE(hasGrid(*platform, map.entityLinkManager()));
    CHECK(gridOwners(map, *pose).empty());
    CHECK(
      poseOwners(*pose, map.entityLinkManager())
      == std::vector<EntityNodeBase*>{platform});
    CHECK(poseOwners(*platform, map.entityLinkManager()).empty());
    REQUIRE(clearEntityPoses(map, *platform, PosesKey));

    auto* start = createGridVertex(map, *platform, poseClass, nullptr, true);
    REQUIRE(start);
    CHECK(hasGrid(*platform, map.entityLinkManager()));
    CHECK(gridOwners(map, *start) == std::vector<EntityNode*>{platform});

    removeNodes(map, {start});
    CHECK_FALSE(hasGrid(*platform, map.entityLinkManager()));
    auto* replaced = createGridVertex(map, *platform, poseClass, nullptr, true);
    REQUIRE(replaced);
    CHECK(
      *platform->entity().property(StartKey) == *replaced->entity().property(Targetname));
    CHECK(hasGrid(*platform, map.entityLinkManager()));
  }

  SECTION("Poses can be reordered, removed and cleared")
  {
    auto* p1 = createEntityPose(map, *platform, PosesKey);
    auto* p2 = createEntityPose(map, *platform, PosesKey);
    auto* p3 = createEntityPose(map, *platform, PosesKey);
    REQUIRE((p1 && p2 && p3));
    const auto list = [&] { return *platform->entity().property(PosesKey); };
    REQUIRE(list() == "pose_definition_1 pose_definition_2 pose_definition_3");

    CHECK(moveEntityPose(map, *platform, PosesKey, *p3, -1));
    CHECK(list() == "pose_definition_1 pose_definition_3 pose_definition_2");
    CHECK_FALSE(moveEntityPose(map, *platform, PosesKey, *p1, -1));

    // a pose another entity also lists is unlinked, not deleted
    auto* other = static_cast<EntityNode*>(addNode(
      map,
      parentForNodes(map),
      std::make_unique<EntityNode>(Entity{{
        {Classname, platformClassname},
        {PosesKey, "pose_definition_1"},
      }})));
    addNode(map, *other, createBrushNode(map));

    CHECK(removeEntityPoses(map, *platform, PosesKey, {"pose_definition_3"}));
    CHECK(list() == "pose_definition_1 pose_definition_2");
    CHECK(map.findNodes<EntityNode>("pose_definition_3").empty());

    CHECK(clearEntityPoses(map, *platform, PosesKey));
    CHECK(list().empty());
    CHECK(map.findNodes<EntityNode>("pose_definition_2").empty());
    CHECK_FALSE(map.findNodes<EntityNode>("pose_definition_1").empty());

    // one undo step brings the cleared poses back
    map.undoCommand();
    CHECK(list() == "pose_definition_1 pose_definition_2");
    CHECK_FALSE(map.findNodes<EntityNode>("pose_definition_2").empty());
  }

  SECTION("A pose list only links its pose class")
  {
    auto* pose = createEntityPose(map, *platform, PosesKey);
    REQUIRE(pose);
    CHECK(canLinkEntity(*platform, PosesKey, *pose));
    CHECK_FALSE(canLinkEntity(*platform, PosesKey, *platform));
    CHECK(canLinkEntity(*platform, StopsKey, *platform));    // no class named: anything
    CHECK_FALSE(canLinkEntity(*platform, Classname, *pose)); // not a link property

    // several classes named
    auto* waypoint = static_cast<EntityNode*>(addNode(
      map,
      parentForNodes(map),
      std::make_unique<EntityNode>(Entity{{{Classname, waypointClass}}})));
    CHECK(canLinkEntity(*platform, InputsKey, *waypoint));
    CHECK_FALSE(canLinkEntity(*platform, InputsKey, *pose));
  }

  SECTION("Without a pose classname, an empty list can't make a pose")
  {
    CHECK(poseClassname(map, *platform, StopsKey).empty());
    CHECK(createEntityPose(map, *platform, StopsKey) == nullptr);
  }
}

} // namespace tb::mdl
