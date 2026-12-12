# Artnae Game Engine — Architecture Foundation

> Architectural foundation, repository organization, system responsibilities, and development roadmap.

## 1\. Architectural Vision

Artnae is a general-purpose, modular C++ game engine designed around clean architecture, extensibility, performance, portability, and maintainability.

The engine should provide independently organized systems while maintaining a unified development experience through a central Engine interface.

### Architectural Principles

- **Modularity:** Every major system has a clearly defined responsibility and boundary.
- **Extensibility:** Systems should accommodate future functionality without requiring fundamental architectural changes.
- **Separation of Concerns:** Engine functionality, platform-specific implementations, external dependencies, and application code must remain separated.
- **Consistency:** Naming conventions, interfaces, ownership, and organizational patterns must remain consistent.
- **Performance:** Avoid unnecessary abstractions, allocations, dependencies, and hidden overhead.
- **Portability:** Platform-specific functionality must be isolated behind appropriate abstractions.
- **Maintainability:** Systems must remain understandable, testable, and independently maintainable.
- **Developer Experience:** Public APIs should be intuitive, predictable, and properly documented.

## 2\. Repository Architecture

The repository separates the engine implementation from its consuming application.

``` text
Artnae/
├── Engine/
│   ├── Artnae/
│   │   ├── Core/
│   │   ├── Platform/
│   │   ├── Window/
│   │   ├── Input/
│   │   ├── Graphics/
│   │   ├── Resources/
│   │   ├── ECS/
│   │   ├── Scene/
│   │   ├── Audio/
│   │   ├── Physics/
│   │   ├── Animation/
│   │   ├── Scripting/
│   │   ├── UI/
│   │   ├── Editor/
│   │   ├── PCH/
│   │   └── Engine.h
│   │
│   ├── External/
│   │
│   └── CMakeLists.txt
│
├── Sandbox/
│   ├── src/
│   │   └── main.cpp
│   └── CMakeLists.txt
│
├── Tests/
│
├── Documentation/
│
├── CMakeLists.txt
└── README.md
```

### Directory Responsibilities

| Directory | Responsibility |
| --- | --- |
| `Engine/Artnae/` | Engine-owned systems and implementation |
| `Engine/External/` | Third-party dependencies and external libraries |
| `Engine/Artnae/PCH/` | Precompiled header configuration and shared compilation headers |
| `Sandbox/` | Application consuming and testing the engine |
| `Tests/` | Automated testing |
| `Documentation/` | Architecture, API references, guides, and decisions |

## 3\. System Organization

### 3.1 General Organization Rules

Every major system must follow a consistent organizational structure.

1. Each system owns its headers and implementation files.
2. Headers and corresponding source files are colocated.
3. Every major system provides a public umbrella header named after the system.
4. The umbrella header gathers the system's intended public headers.
5. Internal implementation details must not be exposed through public umbrella headers.
6. No implementation files should exist directly inside a system's root directory.
7. Subsystems must be organized according to their responsibilities.
8. Systems must not access another system's internal implementation unnecessarily.

Example:

``` text
Core/
├── Core.h
│
├── Application/
│   ├── Application.h
│   └── Application.cpp
│
├── Events/
│   ├── Event.h
│   ├── EventDispatcher.h
│   ├── EventQueue.h
│   └── Event.cpp
│
├── Memory/
│   ├── Allocator.h
│   ├── MemoryManager.h
│   └── MemoryManager.cpp
│
└── Logging/
    ├── Logger.h
    └── Logger.cpp
```

Public consumption:

``` cpp
#include <Artnae/Core/Core.h>
```

Specific public functionality may also be included directly:

``` cpp
#include <Artnae/Core/Application/Application.h>
```

The umbrella header must never become a mechanism for exposing private implementation details.

## 4\. System Responsibilities and Internal Structures

The following structures establish the intended architectural direction. They are not requirements to create every directory immediately.

### 4.1 Core

**Objective:** Provide fundamental infrastructure used throughout the engine.

``` text
Core/
├── Core.h
├── Application/
├── Events/
├── Memory/
├── Logging/
├── Math/
├── Time/
└── Containers/
```

Responsibilities:

- Application lifecycle.
- Event infrastructure and dispatching.
- Memory management and allocation.
- Logging and diagnostics.
- Mathematical primitives.
- Time management.
- Fundamental containers and utilities.

Core must remain independent of higher-level engine systems.

### 4.2 Platform

**Objective:** Abstract operating-system-specific functionality.

``` text
Platform/
├── Platform.h
├── Filesystem/
├── Threading/
├── DynamicLibrary/
├── SystemInfo/
├── FileDialogs/
└── Implementations/
    ├── Windows/
    ├── Linux/
    └── MacOS/
```

Responsibilities:

- Filesystem operations.
- Threading and synchronization.
- Dynamic library loading.
- System information.
- Platform-specific functionality.

Platform-specific implementations must remain isolated from the public cross-platform interfaces.

### 4.3 Window

**Objective:** Provide native window management.

``` text
Window/
├── Window.h
├── Window/
├── WindowConfig/
├── WindowEvents/
└── Monitor/
```

Responsibilities:

- Window creation and destruction.
- Window properties and configuration.
- Fullscreen and windowed modes.
- Resizing and positioning.
- Monitor management.
- Window events.

### 4.4 Input

**Objective:** Provide unified input handling.

``` text
Input/
├── Input.h
├── Keyboard/
├── Mouse/
├── Gamepad/
├── InputActions/
└── InputMapping/
```

Responsibilities:

- Keyboard input.
- Mouse input.
- Gamepad support.
- Input actions.
- Configurable input mappings.

### 4.5 Graphics

**Objective:** Provide the rendering infrastructure and graphics abstraction architecture.

``` text
Graphics/
├── Graphics.h
│
├── RHI/
│   ├── RHI.h
│   ├── Device/
│   ├── Buffers/
│   ├── Textures/
│   ├── Pipelines/
│   ├── Command/
│   └── Synchronization/
│
├── Renderer/
│   ├── Renderer.h
│   ├── RenderGraph/
│   ├── RenderPass/
│   ├── RenderQueue/
│   └── RenderTarget/
│
├── Camera/
│   ├── Camera.h
│   ├── PerspectiveCamera/
│   └── OrthographicCamera/
│
├── Shaders/
│   ├── Shaders.h
│   ├── Shader/
│   └── ShaderCompiler/
│
├── Materials/
│   ├── Materials.h
│   ├── Material/
│   └── MaterialProperties/
│
├── Geometry/
│   ├── Geometry.h
│   ├── Mesh/
│   └── Vertex/
│
└── Lighting/
    ├── Lighting.h
    ├── Light/
    └── Shadow/
```

Responsibilities:

- Rendering Hardware Interface (RHI).
- Graphics device management.
- GPU resources and commands.
- Rendering pipeline.
- Render graph and render passes.
- Cameras and projections.
- Shader management.
- Materials and geometry.
- Lighting and shadows.

The RHI must isolate higher-level rendering functionality from graphics API implementations.

### 4.6 Resources

**Objective:** Manage engine assets and runtime resources.

``` text
Resources/
├── Resources.h
├── Asset/
├── AssetManager/
├── Resource/
├── ResourceCache/
├── ResourceLoader/
├── Serialization/
└── Importers/
```

Responsibilities:

- Asset loading.
- Resource lifecycle management.
- Resource caching.
- Serialization.
- Asset importing.
- Resource identification and tracking.

### 4.7 ECS

**Objective:** Provide an Entity Component System architecture.

``` text
ECS/
├── ECS.h
├── Entity/
├── Component/
├── Registry/
├── System/
├── Query/
└── Events/
```

Responsibilities:

- Entity identification.
- Component storage.
- Entity registry.
- System execution.
- Component queries.
- Efficient entity management.

### 4.8 Scene

**Objective:** Provide world and scene management.

``` text
Scene/
├── Scene.h
├── World/
├── SceneGraph/
├── SceneManager/
├── GameObject/
├── Transform/
└── Serialization/
```

Responsibilities:

- Scene creation and destruction.
- World management.
- Object hierarchy.
- Transform management.
- Scene serialization.
- ECS integration.

### 4.9 Audio

**Objective:** Provide a unified audio subsystem.

``` text
Audio/
├── Audio.h
├── AudioDevice/
├── AudioSource/
├── AudioListener/
├── AudioBuffer/
├── AudioMixer/
└── AudioEffects/
```

Responsibilities:

- Audio playback.
- Audio sources and listeners.
- Audio mixing.
- Volume management.
- Audio effects.
- Spatial audio.

### 4.10 Physics

**Objective:** Provide physical simulation and collision management.

``` text
Physics/
├── Physics.h
├── World/
├── Bodies/
├── Colliders/
├── Collision/
├── Constraints/
└── Queries/
```

Responsibilities:

- Physics world management.
- Rigid-body simulation.
- Collision detection.
- Collision response.
- Constraints.
- Physics queries.

### 4.11 Animation

**Objective:** Provide animation infrastructure.

``` text
Animation/
├── Animation.h
├── Skeleton/
├── AnimationClip/
├── Animator/
├── BlendTree/
└── Controllers/
```

Responsibilities:

- Skeleton management.
- Animation clips.
- Animation playback.
- Animation blending.
- Animation controllers.

### 4.12 Scripting

**Objective:** Integrate scripting capabilities into the engine.

``` text
Scripting/
├── Scripting.h
├── Runtime/
├── Bindings/
├── Script/
└── Integration/
```

Responsibilities:

- Script runtime integration.
- Engine API bindings.
- Script lifecycle management.
- Gameplay scripting.
- Communication between scripts and engine systems.

### 4.13 UI

**Objective:** Provide runtime user-interface infrastructure.

``` text
UI/
├── UI.h
├── Elements/
├── Layout/
├── Styling/
├── Input/
└── Rendering/
```

Responsibilities:

- UI elements.
- Layout management.
- Styling.
- UI interaction.
- UI rendering.

### 4.14 Editor

**Objective:** Provide visual development and engine management tools.

``` text
Editor/
├── Editor.h
├── Panels/
├── Viewport/
├── Inspector/
├── Hierarchy/
├── AssetBrowser/
├── Gizmos/
└── Project/
```

Responsibilities:

- Editor lifecycle.
- Scene viewport.
- Object inspection.
- Hierarchy management.
- Asset browsing.
- Transform gizmos.
- Project management.

The Editor must consume engine systems through their public interfaces rather than owning their implementations.

## 5\. Engine Integration

The Engine system provides the unified interface through which applications initialize and coordinate engine functionality.

``` text
Engine/
├── Engine.h
├── Engine/
├── Configuration/
├── Lifecycle/
└── Systems/
```

Responsibilities:

- System initialization and shutdown.
- Engine configuration.
- Application lifecycle integration.
- Coordinating system dependencies.
- Runtime execution.

The Engine must orchestrate systems rather than absorb their implementations.

The public engine interface should remain convenient without preventing independent system usage.

## 6\. Precompiled Headers

The `PCH/` directory belongs inside `Engine/Artnae/`.

``` text
PCH/
├── PCH.h
└── PCH.cpp
```

Responsibilities:

- Centralized precompiled-header configuration.
- Frequently used stable headers.
- Reduced compilation overhead.

PCH must remain an optional compilation optimization. Engine correctness and public interfaces must never depend on consumers using the same precompiled header.

Avoid including frequently changing or rarely used headers unnecessarily.

## 7\. External Dependencies

Third-party libraries belong inside:

``` text
Engine/
└── External/
```

External dependencies must remain separate from engine-owned code.

Requirements:

- Prefer Git submodules when appropriate.
- Record dependency versions or commits.
- Avoid modifying third-party source unnecessarily.
- Keep dependency configuration centralized.
- Link dependencies through CMake targets.
- Do not expose third-party implementation details through public Artnae headers unless explicitly required by the public API.

## 8\. CMake Architecture

Artnae must use a three-level CMake configuration.

``` text
Artnae/
├── CMakeLists.txt
│
├── Engine/
│   └── CMakeLists.txt
│
└── Sandbox/
    └── CMakeLists.txt
```

### Root CMakeLists.txt

Responsibilities:

- Project declaration.
- C++ standard configuration.
- Global build options.
- Adding Engine and Sandbox subdirectories.
- Global build configuration.

### Engine/CMakeLists.txt

Responsibilities:

- Defining the Artnae static library.
- Registering engine source files.
- Configuring public include directories.
- Configuring private implementation paths.
- Managing external dependencies.
- Configuring PCH.
- Exposing appropriate compile features and definitions.

The engine must be built as a static library:

``` cmake
add_library(Artnae STATIC
    # Engine source files
)
```

Its public headers must be accessible through the engine target.

### Sandbox/CMakeLists.txt

Responsibilities:

- Defining the Sandbox executable.
- Registering application source files.
- Linking the Artnae static library.
- Configuring application-specific dependencies.

Example:

``` cmake
add_executable(Sandbox
    src/main.cpp
)

target_link_libraries(Sandbox
    PRIVATE Artnae
)
```

### Build Flow

``` text
Root CMake
    │
    ├── Engine
    │     └── Builds libArtnae.a
    │
    └── Sandbox
          └── Links Artnae
                │
                └── Sandbox executable
```

The static library must be built by the Engine target and linked to Sandbox through CMake target relationships. Avoid manually copying library artifacts or hardcoding build output paths.

## 9\. Testing and Documentation

Testing and documentation must accompany development rather than being postponed until the engine is complete.

### Tests

``` text
Tests/
├── Core/
├── Platform/
├── Window/
├── Input/
├── Graphics/
├── Resources/
├── ECS/
├── Scene/
└── ...
```

Requirements:

- Unit tests for individual components.
- Integration tests for interacting systems.
- Regression tests for fixed defects.
- Automated testing through CMake and the selected testing framework.

### Documentation

``` text
Documentation/
├── Architecture/
├── Systems/
├── API/
├── Guides/
└── Decisions/
```

Documentation must describe public APIs, system responsibilities, dependencies, usage, and important architectural decisions.

Architecture Decision Records (ADRs) should document significant design choices and their reasoning.

## 10\. Development Roadmap

Development should follow dependency order, introducing systems only when their foundations are available.

| Phase | Systems | Primary Objective |
| --- | --- | --- |
| 01 | Core | Fundamental infrastructure |
| 02 | Platform | Operating-system abstraction |
| 03 | Window | Native window management |
| 04 | Input | Input infrastructure |
| 05 | Graphics | Rendering architecture |
| 06 | Resources | Asset and resource management |
| 07 | ECS | Entity-component-system |
| 08 | Scene | World and scene management |
| 09 | Audio | Audio infrastructure |
| 10 | Physics | Physical simulation |
| 11 | Animation | Animation infrastructure |
| 12 | Scripting | Gameplay scripting |
| 13 | UI | Runtime user interfaces |
| 14 | Editor | Visual development tools |
| 15 | Engine Integration | Complete system orchestration |

Testing, documentation, Sandbox integration, and build configuration must progress continuously across all phases.

The roadmap is a development guide, not a requirement to implement every proposed feature regardless of necessity.

## 11\. Dependency Rules

The engine must maintain an explicit and controlled dependency graph.

Core principles:

- Core must not depend on higher-level systems.
- Platform must not depend on the Engine facade.
- Window must use Platform abstractions.
- Input must integrate with appropriate platform and window facilities.
- Graphics must use Core and Platform abstractions where necessary.
- Resources must remain reusable and independent of application-specific logic.
- ECS must not depend on Graphics.
- Scene may integrate with ECS and Resources.
- Audio and Physics must remain independent of Graphics.
- Animation may integrate with Scene and ECS.
- UI may integrate with Graphics and Input through defined interfaces.
- Scripting must communicate with engine systems through controlled bindings.
- Editor must consume public engine interfaces.
- Engine coordinates systems without creating unnecessary circular dependencies.

Actual dependencies must be justified by functionality rather than directory proximity.

## 12\. Architectural Constraints

The following rules are fundamental to the project:

1. Do not implement functionality merely to populate directories.
2. Do not introduce unnecessary abstractions.
3. Do not create circular dependencies.
4. Do not expose internal implementation details through public headers.
5. Do not allow Sandbox to become part of the engine implementation.
6. Do not tightly couple engine systems to external libraries.
7. Do not compromise public API stability without justification.
8. Do not treat the proposed directory structure as immutable.
9. Every new system must have a documented responsibility and justified dependencies.
10. Architectural changes must be deliberate and documented.

## 13\. Final Architectural Objective

Artnae should evolve into a general-purpose, modular, maintainable, and extensible game engine.

Its systems must remain independently organized while cooperating through well-defined interfaces.

The architecture should prioritize long-term clarity over premature complexity.

**Build the engine around sound engineering principles, not around the desire to complete a directory tree.**
