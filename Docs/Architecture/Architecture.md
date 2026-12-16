# Artnae Game Engine — Architecture

## 1. Architectural Overview

Artnae is a modular, general-purpose C++ game engine designed around performance, portability, extensibility, and maintainability.

The engine is organized into independent systems with clearly defined responsibilities. Systems communicate through public interfaces and controlled dependencies rather than relying on one another's internal implementations.

### Architectural Principles

- **Modularity:** Each system has a distinct responsibility.
- **Separation of Concerns:** Engine, platform, application, and third-party code remain separate.
- **Performance:** Avoid unnecessary abstractions and overhead.
- **Portability:** Isolate platform-specific functionality.
- **Consistency:** Maintain predictable naming, organization, and interfaces.
- **Maintainability:** Keep systems understandable and independently testable.
- **Extensibility:** Allow systems to evolve without unnecessary architectural changes.

### System Architecture

| System | Responsibility |
|---|---|
| Core | Fundamental engine infrastructure |
| Platform | Operating-system abstraction |
| Window | Native window management |
| Input | Keyboard, mouse, and gamepad input |
| Math | Mathematical operations and types |
| Graphics | Low-level graphics infrastructure |
| Renderer | High-level rendering orchestration |
| Assets | Asset identification, importing, and metadata |
| Resources | Runtime resource loading and management |
| ECS | Entity Component System |
| Scene | World and scene management |
| Audio | Audio playback and processing |
| Physics | Physical simulation and collision |
| Animation | Animation and blending |
| Scripting | Script runtime and engine bindings |
| UI | Runtime user interfaces |
| Editor | Visual development tools |
| Engine | Central engine interface and orchestration |

## 2. Subsystems and Modules

The following defines the responsibilities and intended internal organization of each subsystem. Modules represent architectural boundaries, not a requirement to create empty directories or implement everything immediately.

### 2.1 Core

Provides fundamental infrastructure used throughout the engine.

- **Application:** Application lifecycle and execution.
- **Events:** Event definitions, dispatching, and queuing.
- **Logging:** Logging and diagnostics.
- **Memory:** Allocation and memory management.
- **Time:** Time measurement and frame timing.
- **Containers:** Fundamental engine data structures.

Core must remain independent of higher-level engine systems.

### 2.2 Platform

Provides abstractions over operating-system functionality.

- **Filesystem:** File and directory operations.
- **Threading:** Threads and synchronization.
- **DynamicLibrary:** Dynamic library loading.
- **SystemInfo:** Operating-system and hardware information.
- **FileDialogs:** Native file selection dialogs.
- **Implementations:** Platform-specific implementations.

Platform-specific code must remain isolated behind cross-platform interfaces.

### 2.3 Window

Manages application windows and their properties.

- **Window:** Creation, destruction, and lifecycle.
- **WindowConfig:** Window configuration and properties.
- **WindowEvents:** Window-related events.
- **Monitor:** Monitor information and management.

### 2.4 Input

Provides unified input handling.

- **Keyboard:** Keyboard input.
- **Mouse:** Mouse input and movement.
- **Gamepad:** Gamepad input.
- **InputActions:** Action-based input handling.
- **InputMapping:** Configurable input mappings.

### 2.5 Math

Provides mathematical functionality used throughout the engine.

- **Vectors:** Vector types and operations.
- **Matrices:** Matrix operations and transformations.
- **Quaternions:** Rotation representation and operations.
- **Geometry:** Mathematical geometric primitives.
- **Algorithms:** Common mathematical algorithms.

### 2.6 Graphics

Provides the current low-level graphics implementation. The engine currently targets OpenGL 3.3 through `GraphicsDevice`; it does not yet provide a cross-API RHI.

- **Device:** OpenGL context-bound operations and GPU object lifetime.
- **Buffers:** Persistent indexed mesh vertex and index buffers.
- **Textures:** Persistent 2D RGBA textures.
- **Programs:** Compiled and linked shader programs.

`GraphicsDevice` owns its GPU objects and destroys any remaining objects before its OpenGL context is released. A broader API boundary should be introduced when a second graphics backend is actually needed.

### 2.7 Renderer

Coordinates rendering operations using the current OpenGL `GraphicsDevice` implementation.

- **RenderGraph:** Rendering dependency management.
- **RenderPass:** Individual rendering operations.
- **RenderQueue:** Renderable object organization.
- **RenderTarget:** Rendering destinations.
- **Camera:** Camera configuration and projections.
- **Shaders:** Shader management and compilation.
- **Materials:** Material properties and configuration.
- **Geometry:** Mesh and vertex data.
- **Lighting:** Lights and shadow management.

The current Renderer loads vertex/fragment GLSL files and image files, and reads a small line-oriented `.artmat` description. Material paths are relative to the material file; `vertex` and `fragment` are required, while `texture` and four-component `tint` are optional. Materials created from files own their loaded shader and texture dependencies. Manually assembled materials borrow these handles, and the Renderer prevents referenced shaders or textures from being destroyed. Render graphs, queues, and full resource caching are future work.

Graphics handles low-level GPU infrastructure; Renderer handles how the scene is rendered.

### 2.8 Assets

Manages the identity and source representation of engine assets.

- **Asset:** Asset definitions and identification.
- **Metadata:** Asset information and dependencies.
- **Importers:** Importing external asset formats.
- **Registry:** Asset registration and tracking.
- **Serialization:** Asset metadata serialization.

Assets represent source content independently of runtime usage. The current `AssetCatalog` recursively indexes regular files under a root, returns sorted relative paths with basic extension-based types and sizes, rejects path traversal in lookups, and leaves the previous index intact when a scan fails. It is read-only and does not yet assign persistent GUIDs, import files, or write metadata.

### 2.9 Resources

Manages resources loaded and used during engine execution.

- **Resource:** Runtime resource representation.
- **ResourceLoader:** Resource loading.
- **ResourceCache:** Resource caching.
- **ResourceManager:** Resource lifecycle and access.
- **Serialization:** Runtime resource serialization where required.

Resources handles usable runtime objects, while Assets handles source content. Renderer currently loads shader, texture, and material files into explicit GPU handles; a generic resource cache/manager is not implemented.

### 2.10 ECS

Provides an Entity Component System architecture.

- **Entity:** Entity identification.
- **Component:** Component definitions and storage.
- **Registry:** Entity and component registration.
- **System:** Component processing and system execution.
- **Query:** Component queries.
- **Events:** ECS-related events.

### 2.11 Scene

Manages worlds, scenes, and object organization.

- **World:** World management.
- **SceneGraph:** Object hierarchy.
- **SceneManager:** Scene lifecycle and switching.
- **GameObject:** Scene object representation.
- **Transform:** Position, rotation, and scale.
- **Serialization:** Scene serialization.

Scene integrates with ECS and other engine systems through defined interfaces. The current Scene supports parent-child relationships, cycle-safe reparenting, world-transform evaluation, clear/reset, and versioned file persistence for hierarchy and built-in Transform values. Reparenting and detaching preserve local transforms; destroying an entity removes only that entity and promotes its direct children to roots while retaining their local transforms. Arbitrary ECS component serialization and broader scene lifecycle remain future work.

### 2.12 Audio

Provides audio playback and processing.

- **AudioDevice:** Audio device management.
- **AudioSource:** Audio playback sources.
- **AudioListener:** Listener configuration.
- **AudioBuffer:** Audio data management.
- **AudioMixer:** Audio mixing and volume control.
- **AudioEffects:** Audio processing effects.

### 2.13 Physics

Provides physical simulation and collision functionality.

- **World:** Physics world management.
- **Bodies:** Rigid-body representation.
- **Colliders:** Collision shapes.
- **Collision:** Collision detection and response.
- **Constraints:** Physical constraints.
- **Queries:** Raycasts and other physics queries.

### 2.14 Animation

Provides animation infrastructure.

- **Skeleton:** Skeleton and bone management.
- **AnimationClip:** Animation data.
- **Animator:** Animation playback.
- **BlendTree:** Animation blending.
- **Controllers:** Animation state and control.

### 2.15 Scripting

Integrates scripting capabilities into the engine.

- **Runtime:** Script execution environment.
- **Bindings:** Engine API bindings.
- **Script:** Script representation and lifecycle.
- **Integration:** Communication between scripts and engine systems.

### 2.16 UI

Provides runtime user-interface functionality.

- **Elements:** UI elements and components.
- **Layout:** UI positioning and layout.
- **Styling:** Visual appearance.
- **Input:** UI interaction.
- **Rendering:** UI rendering integration.

The `ArtnaeUI` target wraps the existing ImGui docking submodule with the SDL3 platform and OpenGL3 renderer backends. `UI::ImGuiLayer` owns the ImGui context and backend lifecycle, borrows the application's Window and current OpenGL context, accepts native events through the Window callback, and renders draw data without presenting the frame. The application remains responsible for creating Graphics/Renderer first and presenting after UI rendering. UI capture state is exposed to the application; UI does not take ownership of the engine Input or Renderer systems.

### 2.17 Editor

Provides visual development and engine management tools.

- **Panels:** Editor panels.
- **Viewport:** Scene visualization.
- **Inspector:** Object and component inspection.
- **Hierarchy:** Scene hierarchy management.
- **AssetBrowser:** Asset navigation.
- **Gizmos:** Visual transformation tools.
- **Project:** Project management.

The Editor consumes engine functionality through public interfaces rather than owning engine implementations.

`ArtnaeEditor` is a separate target layered on `ArtnaeUI` and the engine's public Scene and AssetCatalog APIs. Its Viewport, Scene Hierarchy, Inspector, Assets Browser, Console, and Project Settings are separate panel classes. The Viewport and Game panels display Renderer-owned off-screen targets; the panels report their content sizes and the application resizes or recreates those targets through `Renderer` without introducing an Editor-specific rendering system. The default dock layout places Hierarchy and Asset Tree on the left, Game/Viewport tabs at the top centre, Console/Asset Browser tabs at the bottom centre, and Inspector across the right. The first launch builds this layout, the Panels menu can reset it, and `SetLayoutFile` makes ImGui load and save customized docking state between sessions.

### 2.18 Engine

Provides the central interface for initializing, coordinating, and shutting down engine systems.

- **Configuration:** Engine configuration.
- **Lifecycle:** Initialization and shutdown.
- **Systems:** System registration and coordination.
- **Engine Interface:** Public engine entry point.

The Engine coordinates systems without absorbing their implementations.

## 3. System Relationships

Systems must maintain controlled dependencies.

### Dependency Guidelines

- Core must not depend on higher-level systems.
- Platform provides operating-system functionality to other systems.
- Window uses Platform abstractions.
- Input integrates with Window and Platform.
- Math provides reusable mathematical functionality.
- Graphics provides low-level GPU infrastructure.
- Renderer builds upon Graphics.
- Assets manages source content and asset identity.
- Resources manages runtime resource access and lifecycle.
- ECS must not depend on Graphics.
- Scene may integrate with ECS, Assets, and Resources.
- Audio and Physics must remain independent of Graphics.
- Animation may integrate with ECS and Scene.
- UI may integrate with Input and Renderer.
- Scripting communicates through controlled engine bindings.
- Editor consumes public engine interfaces.
- Engine coordinates initialization and system dependencies.

Avoid circular dependencies and unnecessary coupling.

## 4. Repository Structure

The repository separates engine implementation, external dependencies, and consuming applications.

```text
Artnae/
├── Engine/
│   ├── Artnae/
│   │   ├── Animation/
│   │   ├── Assets/
│   │   ├── Audio/
│   │   ├── Core/
│   │   ├── ECS/
│   │   ├── Editor/
│   │   ├── Graphics/
│   │   ├── Input/
│   │   ├── Math/
│   │   ├── PCH/
│   │   ├── Physics/
│   │   ├── Renderer/
│   │   ├── Resources/
│   │   ├── Scene/
│   │   ├── Scripting/
│   │   ├── UI/
│   │   ├── Window/
│   │   └── Engine.h
│   │
│   ├── External/
│   └── CMakeLists.txt
│
├── Sandbox/
│   ├── src/
│   └── CMakeLists.txt
│
├── Documentation/
│   └── Architecture/
│
├── Tests/
│
└── CMakeLists.txt
```

### Organization Rules

1. Each subsystem owns its headers and source files.
2. Related headers and source files should be colocated.
3. Major subsystems should provide public umbrella headers.
4. Internal implementation details must not leak through public interfaces.
5. Avoid implementation files directly inside subsystem root directories.
6. External dependencies belong inside `Engine/External/`.
7. Sandbox must remain separate from engine implementation.
8. Directories must reflect actual functionality, not speculative requirements.

## 5. Build Architecture

Artnae uses CMake and is organized around three primary build configurations.

| Target | Responsibility |
|---|---|
| Root | Project configuration and subdirectory management |
| Engine | Builds the Artnae static library |
| Sandbox | Builds an application linked against Artnae |

The Engine target builds a static library:

```cmake
add_library(Artnae STATIC ...)
```

Sandbox consumes it through CMake target linking:

```cmake
target_link_libraries(Sandbox PRIVATE Artnae)
```

### Build Requirements

- C++20.
- CMake-managed compilation.
- Centralized dependency configuration.
- Target-based include directories and linking.
- PCH used only as a compilation optimization.
- Platform-specific definitions and configuration kept controlled.

## 6. External Dependencies

Third-party libraries are maintained separately from engine-owned code under `Engine/External/`.

Current dependency selections:

- SDL3 — Windowing and platform interaction.
- GLM — Mathematics.
- Bullet — Physics.
- OpenAL Soft — Audio.
- Assimp — Asset importing.
- stb — Image and related utilities.
- ImGui — Editor interface.
- spdlog — Logging.
- glad — OpenGL loading.
- Catch2 — Testing.

Dependencies must be managed through CMake targets where appropriate. Avoid exposing third-party implementation details through public Artnae interfaces unless required.

## 7. Development Status

The architecture describes both existing organization and intended future functionality.

- **Existing:** Directories and files currently present in the repository.
- **In Progress:** Functionality currently being developed.
- **Planned:** Architecture or functionality intended for future implementation.

A directory's existence does not mean its subsystem is implemented.

The current foundation includes Core logging and aligned allocation with statistics, a thread-safe event queue and typed dispatcher, a reusable frame clock and explicit time-step value, GLM-backed vector, matrix, and quaternion aliases, a generational entity registry with dense component storage and multi-component iteration, a Scene wrapper that creates entities with Transform components, perspective and orthographic camera projections, an SDL-backed window lifecycle with window and input event translation, engine-owned key and mouse button codes, per-application keyboard and mouse held/edge state with focus-loss recovery, named input actions, per-frame mouse wheel deltas, and opt-in UTF-8 text input events. The Graphics system creates an SDL-managed OpenGL 3.3 core context and loads entry points through generated GLAD. GraphicsDevice contains the OpenGL calls and owns the context, mesh buffers, and shader programs. Renderer uses device-neutral resource handles and manages material-to-shader dependencies. Mesh buffers are uploaded once and released explicitly or when the device shuts down. The Sandbox animates a cube through its scene Transform and Camera. Catch2 suites exercise Core, ECS, and Math through CTest and GitHub Actions. A larger backend abstraction, render graph, scene graphs, and scene serialization remain future work. The application loop has overridable update, event, and shutdown hooks. The Engine interface, PCH configuration, and CMake targets for the Artnae static library and Sandbox are also in place.

Not every existing source file is necessarily registered in the build yet. Build configuration and implementation status must be kept synchronized as development progresses.

The architecture should be updated whenever significant structural decisions are made.

## 8. Architectural Constraints

1. Do not implement functionality merely to populate directories.
2. Avoid unnecessary abstractions and premature complexity.
3. Prevent circular dependencies.
4. Keep public interfaces separate from private implementations.
5. Keep Sandbox independent of engine implementation.
6. Avoid unnecessary coupling to third-party libraries.
7. Justify dependencies between systems.
8. Keep platform-specific code isolated.
9. Document significant architectural decisions.
10. Prioritize engineering clarity over architectural complexity.

---

**Artnae's objective is to become a modular, maintainable, and extensible game engine built around clearly defined systems, deliberate dependencies, and sound engineering principles.**

