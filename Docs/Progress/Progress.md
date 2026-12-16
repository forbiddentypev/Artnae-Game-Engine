# Artnae Development Progress

Updated: 2026-12-16

## Current Status

The latest published checkpoint is `0616fac` (`feat: add OpenGL 3.3 indexed mesh renderer`), pushed to `origin/main`. The current change set removes the duplicate lowercase ImGui submodule entry, adds automated Core/ECS/Math coverage, and reorganizes OpenGL resource ownership between GraphicsDevice and Renderer. The final build and tests pass locally.

The CMake build succeeds with GCC 15.3.0 and CMake 3.31.10. `ctest --test-dir build --output-on-failure` passes (1 CTest suite, 9 Catch2 cases, 35 assertions). The build directory uses `/usr/bin/gcc` and `/usr/bin/g++` directly because this environment's default `ccache` wrapper cannot write to its cache location. The Sandbox was not visually inspected during this pass.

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
- Renderer shader compilation, indexed vertex/color mesh upload, depth testing, camera/model matrix uniforms, and buffer swapping.
- Sandbox animates and draws a vertex-colored indexed cube through its scene Transform and Camera, and exits through its named `Exit` action or the window close event.
- GraphicsDevice now owns persistent indexed mesh buffers and shader programs; Renderer owns material handles and prevents destroying a shader while a material references it. Device shutdown releases remaining GPU objects before destroying the context.
- Catch2/CTest coverage for Core event queue, timing, and allocation; ECS generation, lifecycle, component iteration; and Math vector, transform, and camera behavior. A GitHub Actions workflow builds and runs CTest on pushes and pull requests.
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

## Remaining Work

- Render graph, richer material/shader formats and loading from assets, and a broader backend abstraction only if a second graphics API is needed.
- Scene graph hierarchy, serialization, and higher-level scene lifecycle.
- ECS scheduling and broader query/view support.
- Audio, physics, animation, scripting, runtime UI, and editor implementations.
- Interactive Sandbox verification and focused tests for the new Core, input, ECS, scene, camera, and renderer behavior.

## Build Notes

Configure and build with:

```sh
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

On the current Linux build, SDL3 was configured with X11 screensaver and X11 testing support disabled because their development packages are unavailable. SDL also reported missing ALSA and Wayland decoration development packages; the build completed with those optional capabilities unavailable. Configure the project with CMake and build normally on systems where the default compiler cache is writable.
