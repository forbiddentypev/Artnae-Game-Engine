# Artnae Development Progress

Updated: 2026-12-16

## Current Status

The latest published checkpoint is `c9a8693` (`docs: record scene persistence checkpoint`), pushed to `origin/main`. The current change set adds a read-only AssetCatalog for indexing project files, with sorted relative paths, basic type detection, and safe lookups. This prepares the project content side for an Editor asset browser while leaving UI and Editor behavior for the user's design instructions.

The CMake build succeeds with GCC. `SDL_VIDEODRIVER=offscreen ARTNAE_REQUIRE_GRAPHICS_TEST=1 ctest --test-dir build --output-on-failure` passes both CTest targets. The suite covers Core/ECS/Math, Scene hierarchy and persistence, AssetCatalog scanning and failure behavior, and the OpenGL graphics smoke test (14 assertions). CI installs Xvfb and requires the graphics test to create a context, compile/load resources, draw, and release them. The Sandbox was not visually inspected during this pass.

## Implemented

- Application lifecycle with overridable update and event hooks, a frame clock, and typed `TimeStep` values.
- SDL3 window creation and teardown, plus event translation for close, resize, focus loss, keyboard, mouse movement/buttons/wheel, and opt-in UTF-8 text input.
- Typed events, category flags, a thread-safe event queue, and type-based dispatch.
- Per-application input state for held and per-frame key/button transitions, pointer position, and wheel deltas. Focus loss clears held state.
- Engine-owned key and mouse button codes, plus named action bindings for keys and mouse buttons.
- Aligned allocation, statistics, and an STL-compatible allocator. Event queue storage and ECS component/sparse arrays use `Allocator<T>`. Statistics include allocations made through `MemoryManager` and `Allocator<T>`; they do not count arbitrary standard-library or third-party allocations.
- Generational entity handles, dense component storage, entity destruction, and mutable or read-only typed iteration over one or multiple component types.
- GLM-backed vector, matrix, and quaternion aliases; scene-created `Transform` components; perspective and orthographic camera projections.
- SDL-managed OpenGL 3.3 core context setup and generated GLAD loader.
- Scene parent-child relationships stored as an internal ECS component. Reparenting rejects invalid entities and cycles, and world matrices compose each entity's local Transform from root to leaf.
- Detaching keeps local Transform values and makes the entity a root. Destroying an entity removes only it; direct children are promoted to roots with their local transforms unchanged, and grandchildren remain attached to those children.
- Scene clear/reset invalidates handles for all Scene-created entities. Version 1 scene files save and load entity hierarchy and local Transform values; malformed records and parent cycles are rejected before the current scene is cleared.
- AssetCatalog scans regular files below a root without following symlinks, returns sorted relative paths and basic extension-based types/sizes, rejects path traversal, and keeps the prior catalog intact if a scan fails.
- Renderer shader compilation, indexed mesh upload with vertex color and UV coordinates, depth testing, texture sampling, camera/model matrix uniforms, and buffer swapping.
- Sandbox animates and draws a textured indexed cube using file-backed shader and material assets, and exits through its named `Exit` action or the window close event.
- GraphicsDevice owns persistent indexed mesh buffers, shader programs, and OpenGL textures. Renderer loads GLSL and image files, parses a small `.artmat` material format, retains material dependencies, rejects destroying referenced shader/texture handles, and releases file-material dependencies when the material is destroyed. Device shutdown releases remaining GPU objects before the context is destroyed.
- Catch2/CTest coverage for Core event queue, timing, and allocation; ECS generation, lifecycle, component iteration; Math vector, transform, and camera behavior; and a separate OpenGL resource smoke test. GitHub Actions builds and runs these tests with Xvfb and Mesa software rendering.
- `.gitmodules` retains the canonical `Engine/External/ImGui` submodule and no longer registers a duplicate lowercase `imgui` path.
- Application shutdown hook releases renderer resources before destroying the window.
- README and architecture documentation updated to distinguish implemented foundations from planned systems.

## Commit Checkpoints

- `fd8669d` — SDL window and application event loop.
- `653a214` through `c919262` — input state, engine key/button codes, frame transitions, Sandbox flow, timing, focus-loss recovery, wheel input, and text input.
- `0a8c847` — tracked aligned allocator; `491e406` — build and feature guide.
- `be80d10` and `93fbb6c` — generational ECS registry and multi-component iteration.
- `9532949` — GLM Math aliases; `212ff1f` — Scene transforms.
- `70adf59` and `0b2a86a` — camera projections and view-matrix correction.
- `75688ce` — named input action mappings.
- `34b600e` — tracked allocator integration for ECS storage.
- `8c17160` — read-only multi-component ECS iteration.
- `beb9742` — visible SDL triangle rendering in the Sandbox.
- `0616fac` — initial OpenGL 3.3 core indexed-mesh rendering.
- `6b0dcd6` — explicit GraphicsDevice resource ownership and Core/ECS/Math tests.
- `b854904` — persistent textures, file-backed shaders/materials, textured Sandbox assets, and headless-capable OpenGL smoke-test configuration.
- `d03da45` — parent-child queries, cycle-safe reparenting, world-transform composition, defined detach/destroy semantics, and Scene tests.
- `4a581d1` — deterministic entity enumeration, clear/reset, versioned Transform/hierarchy file persistence, and load validation tests.
- Current uncommitted Editor-preparation milestone — read-only AssetCatalog indexing and scan/path safety tests.

## Remaining Work

- Persistent asset IDs, import metadata, and a generic resource cache/manager.
- Serialization for arbitrary ECS components and higher-level scene lifecycle.
- Render graph and broader backend abstraction only if a second graphics API is needed.
- ECS scheduling and broader query/view support.
- Audio, physics, animation, scripting, runtime UI, and editor implementations. Pause before UI/Editor implementation for user-provided design instructions.
- Focused tests for input and renderer edge cases; interactive Sandbox verification.

## Build Notes

Configure and build with:

```sh
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

On the current Linux build, SDL3 was configured with X11 screensaver and X11 testing support disabled because their development packages are unavailable. SDL also reported missing ALSA and Wayland decoration development packages; the build completed with those optional capabilities unavailable. The graphics smoke test passed using SDL's offscreen OpenGL driver. Local execution skips the test only if no usable display is available; CI runs it under Xvfb with the display marked as required. Configure the project with CMake and build normally on systems where the default compiler cache is writable.
