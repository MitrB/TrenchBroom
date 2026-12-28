# TrenchBroom Coding Agent Guidance

## DBYTM fork
This checkout is a fork tailored as the map editor for the DBYTM Godot game (sibling
checkout `../dbytm`, see its `AGENTS.md`). Maps are imported into Godot by a modified
func_godot vendored in that repo.
- Branches: everything is on `master` (upstream TrenchBroom plus fork commits on top).
  Keep fork changes as small, self-contained commits so they can be rebased onto new
  upstream releases.
- Fork changes so far:
  - Entity links: a link source value can be a space-separated list of names
    (`EntityLinkManager`, `NodeIndex` indexes each word).
  - FGD type `target_destinations`: a link source holding a list
    (`PropertyValueTypes::LinkSource::list`). func_godot writes it for
    `link_list_properties`; stock TrenchBroom can't parse it.
  - Link types take the classnames they may link, `target_destinations, <a>|<b>`
    (`LinkSource::targetClasses`, written for func_godot's `link_classes`). The link menu only
    offers those, plus wrong links that exist already, so they can be removed.
  - `toggleEntityLink` / `isEntityLinked` (`Map_Entities`) and the 3D view context menu
    entries (`MapViewBase::addLinkActions`), both directions: "Link <property> →
    <entity under cursor>" for the selected entities, and "Link <entity under
    cursor>.<property> → <selection>" (`toggleEntityLinkTargets`), if `canLinkEntity`. A pose is picked before the platform
    it sits in, so on either side it also stands for its platform (`poseOwners`).
  - Entity links drawn last, fuchsia, over all geometry (`LinkRenderer` `alwaysOnTop`).
  - FGD type `target_links`: a two-way link list (`LinkSource::twoWay`), drawn cyan
    with arrows both ways (`isTwoWayLink`, `EntityLinkRenderer::addLink`).
  - FGD type `target_pose, <classname>`: one pose (`poses` without `list`); "Create
    pose" replaces it instead of appending. It starts a grid: `poseOffsets` also ghosts
    every grid node and waypoint (its pose list's class) reachable through point
    entities' links (`reachableOfClass`, two-way links followed both ways).
  - Grid authoring (`MapViewBase::addGridActions` / `addGridVertexActions`, model in
    `createGridVertex`, `setGridStart`, `gridOwners`): on the platform a "Grid" submenu
    (Start grid here; Add grid node / waypoint here, ↔ two-way or → one-way, linked from
    the last vertex added or moved to, kept per platform in `gridTails`; Move to start
    node). On a vertex, "<platform> grid": Move here, Add the next ones from here, Make
    start node. The single pose gets no Create/Clear/Remove pose actions.
    A platform has poses or a grid (`hasGrid`), and the menu blocks starting the other. Link menu
    labels show ↔ for two-way properties.
  - A missing material palette no longer stops all materials from loading.
  - Poses (`mdl/EntityPoses.h` explains the model): FGD type
    `target_poses, <pose classname>` (`LinkSource::poses`/`targetClasses`, written for
    func_godot's `pose_list_properties`) lists pose entities of a brush entity. A brush
    entity's `origin` now moves with it (`Entity::transform`), so with `angles` it
    tracks its own frame. `PoseGhostRenderer` draws each entity's path through its
    poses in order (replacing the entity link lines for pose lists, see
    `isPoseLink`), and for the selected entity wireframe ghosts at its poses
    (`poseOffsets()`) plus pose numbers. The game applies the same transforms.
    Paths, pose boxes and ghosts draw over all geometry, and `MapView3D::pick` sorts
    pose hits first (`isPose`), so an occluded pose is still clickable.
  - 3D view context menu (`MapViewBase::addPoseActions`): on the entity, "Create pose"
    (`createEntityPose`) and "Clear poses" (`clearEntityPoses`); on a pose, a submenu
    per owner: move it here (`moveEntityToPose`), move earlier/later
    (`moveEntityPose`), remove (`removeEntityPoses`, deletes poses no one else lists).
  - Spot lights: `LightConeRenderer` draws a cone for every point entity whose
    definition has `spot_angle` (range/angle in meters, 32 units each, color from
    `light_color`), along its `angles`, so rotating it previews the aim. Point entities
    with `omni_range` get a wireframe sphere of that radius.
  - Dev notes: the label of an `info_dev_note` also shows its `text`, unformatted
    (`EntityRenderer::entityString`).
  - Color properties: the value cell shows a swatch, and editing it opens a color
    dialog (`EntityPropertyModel::colorValue`, `EntityPropertyItemDelegate`).
  - Browser folders: the entity and material browsers have a folder pane (`FolderList`)
    left of the grid. Picking an entity group (classname prefix) or material collection
    shows only that folder (`setFolder` on the views); "All" restores the full list.
  - Per-map hard world bounds: worldspawn `_tb_world_bounds` ("minx miny minz maxx
    maxy maxz", same format as `_tb_soft_map_bounds`) replaces the ±32768 default
    (`MapReader::createNodes` builds brushes in it, `Map` keeps it). Edits take effect
    after save + File > Revert.
- Patched dependencies: if a CMake reconfigure fails with "Reversed (or previously
  applied) patch detected", reset that checkout (`git -C build/_deps/<name>-src
  checkout -- .`) and build again.
- The DBYTM game config and FGD aren't in this repo. They're exported from Godot by
  func_godot; `build/app/TrenchBroom/games/DBYTM` is a directory junction to the export
  folder. Recreate it after a clean build.
- Windows build (Qt 6.10.3 from aqtinstall in `C:\Qt`, VS 2022, Ninja), from a shell
  where `vcvarsall.bat x64` has been run:
  - `cmake -S . -B build -GNinja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="C:\Qt\6.10.3\msvc2022_64"`
  - `cmake --build build --target TrenchBroom` (or a `<Name>LibTest` target)
  - Linking fails while `TrenchBroom.exe` is running. Ask the user to close it instead
    of killing it, since they may have unsaved map changes.

## Project structure
- The project contains several applications under /app. The main application target is TrenchBroom.
- Most code lives in libraries under /lib.
- Each application target and library target has its own CMakeLists.txt file.
- Shared CMake utilities are in /cmake.
- Each library usually has a <Name>LibTest target for its tests, for example TbMdlLibTest.
- Some libraries also have a <Name>TestUtilsLib target for shared test helpers, and some of those have a matching <Name>TestUtilsLibTest target.

## Build and test
- TrenchBroom uses CMake as its build system.
- In Visual Studio Code, prefer CMake Tools for builds.
- Build the narrowest relevant target instead of building the whole workspace when possible.
- For library changes, prefer the corresponding <Name>LibTest target to validate the change.
- Always build the relevant test target before running tests.
- Tests use Catch2.
- If VS Code test discovery is unavailable, run the built test executable directly from the build tree, for example build/lib/TbMdlLib/test/TbMdlLibTest.
- Use --list-tests to discover available tests and Catch2 filters to run a focused subset.
- Prefer `ctest --test-dir <build>/lib/<Name>/test -j` over invoking the test binary directly. `catch_discover_tests` registers every Catch2 test case as its own CTest test, so `-j` (no thread count — let ctest pick) runs them in parallel and is markedly faster than one sequential process. Build the test target first; ctest does not build.
- Use Build.md for platform-specific setup and dependency details.

### Code coverage
- **Enable coverage instrumentation**: Pass `-DTB_ENABLE_GCOV=1` for gcov-compatible coverage (works with GCC or Clang) or `-DTB_ENABLE_LCOV=1` for LLVM source-based coverage (Clang only).
- **Generate coverage data**: 
  - For gcov: Build and run tests normally. `.gcno` and `.gcda` files are automatically generated in the build tree.
  - For LLVM/lcov: Run tests with `LLVM_PROFILE_FILE=default.profraw <test-executable>` to generate `.profraw` profile data.
- **Analyze coverage**: Use coverage tools to identify uncovered code paths, untested branches, and low-coverage functions.
- **Guide test improvements**: When reviewing or creating tests, examine coverage reports to identify and address gaps:
  - Suggest new tests for uncovered code paths or error conditions.
  - Improve existing tests to cover branch conditions not yet exercised.
  - Identify edge cases or exception handling that lack test coverage.
- **Reference coverage in commit messages**: When submitting test improvements motivated by coverage analysis, mention that coverage-guided testing was used to identify gaps.

## Test structure
- For each compilation unit, tests are usually in one file named tst_<CompilationUnit>.cpp.
- Prefer one test case per class.
- Prefer one section per member function.
- For free functions, prefer one test case per file and one section per function.

## Code style
- Format changes with clang-format. The repository style is defined in /.clang-format.
- Respect the existing include ordering rules from /.clang-format. In particular, Qt headers must come first.
- Follow the surrounding file's style and patterns unless there is a clear reason not to.

## Git History
- Keep the git history as clean as possible.
- Avoid unnecessary churn, including changing the same code multiple times in a branch when a cleaner edit is possible.
- Prefer changes that read like a clean transformation from the original state to the desired result.
- When creating a series of commits, keep each commit coherent, buildable, and with the relevant tests passing when practical.
- When asked to write commit messages, explain why the change was made in the context of a feature or bug fix, not just what changed.