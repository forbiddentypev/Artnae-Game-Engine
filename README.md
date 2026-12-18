# Artnae Game Engine

Artnae is a modular game engine foundation written in C++20. The project aims to provide a flexible, efficient, and maintainable base for game development.

## Build

Requirements:

- CMake 3.20 or newer.
- A C++20 compiler and a C compiler for the vendored SDL3 build.
- SDL3 platform development dependencies for the native video backend. On Linux, SDL3 detects the available X11 and Wayland development packages during configuration.

Configure and build the engine and Sandbox:

```sh
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

The default build includes SDL3, GLAD, the static `Artnae` library, and the `Sandbox` executable. The Sandbox requests an OpenGL 3.3 core context, renders a rotating indexed cube with depth testing, and closes when Escape is pressed or the window close button is used.

## Projects

Artnae projects store human-readable settings in a `.art` file at the project root and generated asset metadata in `.artnae/`. In the Editor, open the **Project** menu or **Project Hub** to create a project, open an existing `.art` file, or import an existing folder without moving, overwriting, or deleting its files. Native SDL3 file/folder dialogs are used when available; otherwise the same flow works through the text fields.

Launch the Sandbox directly into an existing project:

```sh
./build/bin/Sandbox path/to/Project.art
```

The `.art` path can also come from an operating-system file association that launches the executable with the project path as its first argument. Artnae only supports this command-line invocation; it does not register OS file associations or install an association handler. With no project argument, the Sandbox opens the Project Hub over the demo cube scene.

## Implemented foundation

- Application lifecycle with update and event hooks.
- SDL-backed window creation, teardown, and event translation.
- Typed window, keyboard, mouse, and UTF-8 text events with a thread-safe queue and dispatcher.
- Per-application keyboard and mouse state, including per-frame transitions and focus-loss recovery.
- Named input actions bindable to engine keys and mouse buttons.
- Frame timing through `FrameClock` and `TimeStep`.
- Aligned allocation with allocation statistics and an STL-compatible allocator.
- Generational entity handles and dense component storage with mutable and read-only multi-component iteration.
- GLM-backed vector, matrix, and quaternion types through the Artnae Math umbrella.
- Scene entity creation, parent-child hierarchy, cycle-safe reparenting, composed world transforms, clear/reset behavior, and versioned file persistence for built-in transforms and hierarchy.
- Read-only AssetCatalog scanning with sorted relative paths, common file type detection, size metadata, path-safe lookup, and preservation of the previous catalog if a scan fails.
- ImGui docking UI infrastructure in the separate `ArtnaeUI` target, with SDL3/OpenGL3 backends, native event forwarding, frame lifecycle, and input-capture queries.
- A separate `ArtnaeEditor` target with modular Viewport, Scene Hierarchy, Inspector, Assets Browser, Console, and Project Settings panels. Its centralized Artnae theme styles ImGui surfaces, docking, tabs, controls, tables, and interaction states in a restrained charcoal-and-copper palette. The Sandbox demonstrates the editor over the rendered cube.
- Perspective and orthographic cameras with transform-based view matrices.
- SDL-managed OpenGL 3.3 core context creation and GLAD function loading.
- OpenGL shader compilation, depth-tested indexed mesh rendering, and scene transform/camera matrix submission.
- Sandbox rendering of a rotating, vertex-colored cube through the indexed mesh path.
- Renderer-managed persistent mesh, shader, and texture resources. Shaders load from GLSL files, and `.artmat` files describe shader paths, optional texture paths, and tint; materials keep their dependencies alive.
- Catch2 tests for Core timing/events/memory, ECS entity/component behavior, Math/Transform/Camera behavior, and an OpenGL resource smoke test. GitHub Actions runs the graphics smoke test with Xvfb and Mesa software rendering.
- Core logging through spdlog.

The current OpenGL 3.3 renderer is a focused implementation with persistent mesh, shader, and texture ownership; it is not a broad render hardware interface. Scene files currently persist hierarchy and built-in Transform values; arbitrary ECS components and assets are not serialized yet. AssetCatalog is a read-only file index rather than a full asset database or importer. The first UI/Editor foundation is in place with renderer-owned off-screen Viewport and Game targets, dockable default layout, layout reset controls, and persisted ImGui layout settings. Project settings are not yet persisted. Render graphs, audio, physics, animation, and scripting remain planned or in progress. ECS currently provides the entity registry and component storage foundation. The presence of a subsystem header does not mean that subsystem is implemented.

For detailed design principles, subsystem boundaries, and development status, see [Architecture.md](Docs/Architecture/Architecture.md).
