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

#include "kd/vector_utils.h"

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
}

} // namespace tb::mdl
