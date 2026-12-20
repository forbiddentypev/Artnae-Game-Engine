#include "RuntimeApplication.h"

#include <Core/Logging/Logger.h>
#include <UI/UI.h>
#include <glm/gtc/matrix_inverse.hpp>
#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>
#include <utility>
#include <vector>

namespace Artnae
{
    namespace
    {
        std::uint64_t Key(Entity e) { return (std::uint64_t(e.GetGeneration()) << 32) | e.GetIndex(); }
    }

    void RegisterRuntimeComponents()
    {
        static std::once_flag once;
        std::call_once(once, [] {
            RegisterComponentSerializer(MakeComponentSerializer<RenderableComponent>("Renderable", 1,
                [](const auto& c, ComponentWriter& w, std::string&) {
                    w.AssetId("model", c.Model); w.AssetId("material", c.Material); w.Int("mesh", c.MeshIndex);
                    w.Bool("skinned", c.Skinned); w.Bool("visible", c.Visible); w.Bool("shadows", c.CastShadows); return true;
                },
                [](auto& c, const ComponentReader& r, std::string& e) {
                    return r.AssetId("model", c.Model) && r.AssetId("material", c.Material) &&
                        r.Int("mesh", c.MeshIndex) && r.Bool("skinned", c.Skinned) &&
                        r.Bool("visible", c.Visible) && r.Bool("shadows", c.CastShadows) && r.Finish(e);
                }));
            RegisterComponentSerializer(MakeComponentSerializer<AnimatorComponent>("Animator", 1,
                [](const auto& c, ComponentWriter& w, std::string&) {
                    w.AssetId("model", c.Model); w.String("clip", c.ClipName); w.Float("time", c.Time);
                    w.Float("speed", c.Speed); w.Bool("loop", c.Loop); w.Bool("playing", c.Playing); return true;
                },
                [](auto& c, const ComponentReader& r, std::string& e) {
                    return r.AssetId("model", c.Model) && r.String("clip", c.ClipName) &&
                        r.Float("time", c.Time) && r.Float("speed", c.Speed) &&
                        r.Bool("loop", c.Loop) && r.Bool("playing", c.Playing) && r.Finish(e);
                }));
            PhysicsWorld::RegisterSerializers();
            AudioSystem::RegisterSerializers();
        });
    }

    struct RuntimeApplication::Impl
    {
        struct GpuMesh
        {
            Renderer* Device = nullptr;
            MeshHandle Handle;
            ~GpuMesh() { if (Device && Handle) Device->DestroyMesh(Handle); }
        };
        struct GpuMaterial
        {
            Renderer* Device = nullptr;
            MaterialHandle Handle;
            ShaderHandle Shader;
            TextureHandle Texture;
            ~GpuMaterial()
            {
                if (!Device) return;
                if (Handle) Device->DestroyMaterial(Handle);
                if (Texture) (void)Device->DestroyTexture(Texture);
                if (Shader) (void)Device->DestroyShader(Shader);
            }
        };
        struct Binding
        {
            Entity EntityId;
            RenderableComponent Description;
            ResourceHandle Model, Material;
            std::shared_ptr<GpuMesh> Mesh;
            std::shared_ptr<GpuMaterial> Surface;
            std::vector<RenderVertex> Vertices;
        };
        std::filesystem::path ProjectFile;
        RuntimeOptions Options;
        ProjectManager Projects;
        Scene World;
        ResourceManager Resources;
        Renderer Render;
        PhysicsWorld Physics;
        AudioSystem Audio;
        AnimationSystem Animation;
        UI::ImGuiLayer UI;
        std::map<std::uint64_t, Binding> Bindings;
        std::map<std::pair<std::uint64_t, std::uint32_t>, std::weak_ptr<GpuMesh>> Meshes;
        std::map<std::uint64_t, std::weak_ptr<GpuMaterial>> Materials;
        float Accumulator = 0;
        bool Initialized = false, Started = false, AudioReady = false, UIReady = false;
    };

    RuntimeApplication::RuntimeApplication(std::filesystem::path projectFile, WindowProperties window, RuntimeOptions options)
        : Application(std::move(window)), m_Impl(std::make_unique<Impl>())
    {
        m_Impl->ProjectFile = std::move(projectFile);
        m_Impl->Options = options;
    }

    RuntimeApplication::~RuntimeApplication() { Shutdown(); }
    Scene& RuntimeApplication::GetScene() noexcept { return m_Impl->World; }
    ResourceManager& RuntimeApplication::GetResources() noexcept { return m_Impl->Resources; }
    Renderer& RuntimeApplication::GetRenderer() noexcept { return m_Impl->Render; }
    PhysicsWorld& RuntimeApplication::GetPhysics() noexcept { return m_Impl->Physics; }
    const Project* RuntimeApplication::GetProject() const noexcept { return m_Impl->Projects.GetActiveProject(); }

    void RuntimeApplication::Fail(const std::string& error)
    {
        m_Success = false;
        ARTNAE_CORE_ERROR("Runtime: {}", error);
        Close();
    }

    void RuntimeApplication::ClearBindings() noexcept
    {
        auto& s = *m_Impl;
        auto& registry = s.World.GetRegistry();
        for (auto& [key, binding] : s.Bindings)
        {
            (void)key;
            if (registry.IsAlive(binding.EntityId))
            {
                if (registry.Has<AnimatorComponent>(binding.EntityId))
                {
                    auto& a = registry.Get<AnimatorComponent>(binding.EntityId);
                    a.RuntimeSkeleton = nullptr; a.RuntimeClip = nullptr;
                }
                if (registry.Has<MeshRenderer>(binding.EntityId)) registry.Remove<MeshRenderer>(binding.EntityId);
            }
            binding.Mesh.reset(); binding.Surface.reset();
            (void)s.Resources.Release(binding.Model);
            (void)s.Resources.Release(binding.Material);
        }
        s.Bindings.clear(); s.Meshes.clear(); s.Materials.clear();
        s.Animation.Reset();
    }

    bool RuntimeApplication::LoadScene(const std::filesystem::path& path, std::string* error)
    {
        auto& s = *m_Impl;
        const auto* project = s.Projects.GetActiveProject();
        if (!project || path.empty()) { if (error) *error = "A project and scene path are required."; return false; }
        Scene replacement;
        std::vector<std::string> warnings;
        if (!replacement.LoadFromFile(project->GetRoot() / path, error, &warnings)) return false;
        for (const auto& warning : warnings) ARTNAE_CORE_WARN("Scene: {}", warning);
        // Validate before replacing the live scene. Loading again preserves Scene's entity ownership.
        ClearBindings();
        s.Audio.Shutdown(); s.AudioReady = false;
        s.Physics.Shutdown();
        if (!s.World.LoadFromFile(project->GetRoot() / path, error, nullptr)) return false;
        if (!s.Physics.Initialize({0,-9.81f,0}, error)) return false;
        if (s.Options.Audio) s.AudioReady = s.Audio.Initialize(error);
        if (s.Options.RequireAudio && !s.AudioReady) return false;
        if (error) error->clear();
        return true;
    }

    bool RuntimeApplication::Initialize(std::string& error)
    {
        auto& s = *m_Impl;
        if (!std::isfinite(s.Options.FixedSeconds) || s.Options.FixedSeconds <= 0)
        { error = "Fixed timestep must be positive."; return false; }
        RegisterRuntimeComponents();
        if (!s.Projects.OpenProject(s.ProjectFile, &error)) return false;
        auto* project = s.Projects.GetActiveProject();
        s.Resources.Initialize(&project->GetAssetRegistry(), project->GetRoot());
        if (!s.Render.Create(GetWindow(), &error)) return false;
        if (!s.Physics.Initialize({0,-9.81f,0}, &error)) return false;
        if (s.Options.Audio)
        {
            s.AudioReady = s.Audio.Initialize(&error);
            if (!s.AudioReady && s.Options.RequireAudio) return false;
            if (!s.AudioReady) { ARTNAE_CORE_WARN("Audio unavailable: {}", error); error.clear(); }
        }
        if (s.Options.UI)
        {
            if (!s.UI.Initialize(GetWindow(), {}, &error)) return false;
            s.UIReady = true;
        }
        const auto& startup = project->GetSettings().StartupScene;
        if (!startup.empty() && !s.World.LoadFromFile(project->GetRoot() / startup, &error)) return false;
        if (!SyncRenderables(error)) return false;
        s.Initialized = true;
        if (!OnGameStart(error)) return false;
        s.Started = true;
        return true;
    }

    bool RuntimeApplication::SyncRenderables(std::string& error)
    {
        auto& s = *m_Impl;
        auto& r = s.World.GetRegistry();
        for (auto it = s.Bindings.begin(); it != s.Bindings.end();)
        {
            auto& b = it->second;
            if (!r.IsAlive(b.EntityId) || !r.Has<RenderableComponent>(b.EntityId) ||
                !(r.Get<RenderableComponent>(b.EntityId) == b.Description))
            {
                if (r.IsAlive(b.EntityId))
                {
                    if (r.Has<AnimatorComponent>(b.EntityId)) {
                        auto& a = r.Get<AnimatorComponent>(b.EntityId); a.RuntimeSkeleton = nullptr; a.RuntimeClip = nullptr;
                    }
                    if (r.Has<MeshRenderer>(b.EntityId)) r.Remove<MeshRenderer>(b.EntityId);
                }
                b.Mesh.reset(); b.Surface.reset();
                (void)s.Resources.Release(b.Model); (void)s.Resources.Release(b.Material);
                it = s.Bindings.erase(it);
            }
            else ++it;
        }
        bool success = true;
        r.Each<RenderableComponent>([&](Entity entity, const RenderableComponent& c) {
            if (!success) return;
            const auto key = Key(entity);
            if (s.Bindings.contains(key)) return;
            Impl::Binding b;
            b.EntityId = entity; b.Description = c;
            b.Model = s.Resources.LoadAsset<ModelData>(c.Model, &error);
            b.Material = s.Resources.LoadAsset<MaterialData>(c.Material, &error);
            auto fail = [&]() {
                b.Mesh.reset(); b.Surface.reset();
                (void)s.Resources.Release(b.Model); (void)s.Resources.Release(b.Material);
                success = false;
            };
            const auto* model = s.Resources.Get<ModelData>(b.Model);
            const auto* material = s.Resources.Get<MaterialData>(b.Material);
            if (!model || !material) { fail(); return; }
            const MeshData* mesh = nullptr;
            if (c.Skinned && c.MeshIndex < model->SkinnedMeshes.size()) mesh = &model->SkinnedMeshes[c.MeshIndex].Mesh;
            if (!c.Skinned && c.MeshIndex < model->Meshes.size()) mesh = &model->Meshes[c.MeshIndex];
            if (!mesh) { error = "Renderable mesh index is invalid."; fail(); return; }
            const auto meshKey = std::make_pair(b.Model.Id, c.MeshIndex);
            if (!c.Skinned) b.Mesh = s.Meshes[meshKey].lock();
            if (!b.Mesh)
            {
                b.Mesh = std::make_shared<Impl::GpuMesh>(); b.Mesh->Device = &s.Render;
                for (const auto& v : mesh->Vertices) b.Vertices.push_back({v.Position, {v.Color.x,v.Color.y,v.Color.z,v.Color.w}, v.TexCoord});
                if (!s.Render.CreateMesh(b.Vertices, mesh->Indices, b.Mesh->Handle, &error)) { fail(); return; }
                if (!c.Skinned) s.Meshes[meshKey] = b.Mesh;
            }
            b.Surface = s.Materials[b.Material.Id].lock();
            if (!b.Surface)
            {
                b.Surface = std::make_shared<Impl::GpuMaterial>(); b.Surface->Device = &s.Render;
                auto& gpu = *b.Surface;
                if (!s.Render.CreateShader(material->Shader.VertexSource, material->Shader.FragmentSource, gpu.Shader, &error))
                { fail(); return; }
                if (material->Texture && !s.Render.CreateTexture(material->Texture->Width, material->Texture->Height,
                    material->Texture->Rgba, gpu.Texture, &error)) { fail(); return; }
                const auto& t = material->Tint;
                if (!s.Render.CreateMaterial({gpu.Shader, {t.x,t.y,t.z,t.w}, gpu.Texture}, gpu.Handle, &error)) { fail(); return; }
                s.Materials[b.Material.Id] = b.Surface;
            }
            if (r.Has<MeshRenderer>(entity)) { error = "Renderable already has a renderer binding."; fail(); return; }
            r.Emplace<MeshRenderer>(entity, MeshRenderer{b.Mesh->Handle, b.Surface->Handle, c.Visible, c.CastShadows});
            s.Bindings.emplace(key, std::move(b));
        });
        if (!success) return false;
        for (auto& [key, b] : s.Bindings)
        {
            (void)key;
            if (!r.Has<AnimatorComponent>(b.EntityId)) continue;
            auto& a = r.Get<AnimatorComponent>(b.EntityId);
            const auto* model = s.Resources.Get<ModelData>(b.Model);
            if (a.Model.IsValid() && a.Model != b.Description.Model)
            { error = "Animator and renderable must reference the same model."; return false; }
            a.RuntimeSkeleton = &model->Rig;
            a.RuntimeClip = nullptr;
            for (const auto& clip : model->Animations)
                if (a.ClipName.empty() || clip.Name == a.ClipName) { a.RuntimeClip = &clip; break; }
        }
        return true;
    }

    void RuntimeApplication::OnUpdate(TimeStep delta)
    {
        auto& s = *m_Impl;
        std::string error;
        if (!s.Initialized && !Initialize(error)) { Fail(error); return; }
        if (!SyncRenderables(error)) { Fail(error); return; }
        const float dt = std::clamp(delta.GetSeconds(), 0.0f, 0.25f);
        OnGameUpdate(dt);
        s.Accumulator += dt;
        while (s.Accumulator >= s.Options.FixedSeconds)
        {
            OnGameFixedUpdate(s.Options.FixedSeconds);
            if (!s.Physics.Step(s.World, s.Options.FixedSeconds, &error)) { Fail(error); return; }
            for (const auto& event : s.Physics.GetCollisionEvents()) OnCollision(event);
            s.Accumulator -= s.Options.FixedSeconds;
        }
        s.Animation.Update(s.World, dt);
        auto& r = s.World.GetRegistry();
        for (auto& [key, b] : s.Bindings)
        {
            (void)key;
            if (!b.Description.Skinned || !r.IsAlive(b.EntityId)) continue;
            const auto* pose = s.Animation.GetPose(b.EntityId);
            const auto* model = s.Resources.Get<ModelData>(b.Model);
            if (!pose || !model) continue;
            const auto& skin = model->SkinnedMeshes[b.Description.MeshIndex];
            std::vector<Math::Vector3> positions;
            SkinPositions(skin.BindPositions, skin.Influences, model->Rig, *pose, positions);
            for (std::size_t i = 0; i < positions.size(); ++i) b.Vertices[i].Position = positions[i];
            if (!s.Render.UpdateMeshVertices(b.Mesh->Handle, b.Vertices)) { Fail("Could not update skinned mesh."); return; }
        }
        if (s.AudioReady && !s.Audio.Update(s.World, s.Resources, &error))
        { Fail(error); return; }
        int width = 0, height = 0;
        if (!s.Render.GetOutputSize(width, height) || width <= 0 || height <= 0) return;
        if (!s.Render.BeginFrame({0.035f,0.055f,0.09f,1})) { Fail("Could not begin frame."); return; }
        bool cameraFound = false;
        r.Each<CameraComponent, Transform>([&](Entity entity, const CameraComponent& c, const Transform&) {
            if (!c.Primary || cameraFound) return;
            cameraFound = true;
            Camera camera;
            const float aspect = float(width) / float(height);
            if (c.Orthographic) camera.SetOrthographic(c.OrthographicHeight, aspect, c.NearPlane, c.FarPlane);
            else camera.SetPerspective(c.VerticalFovDegrees, aspect, c.NearPlane, c.FarPlane);
            (void)s.Render.DrawScene(s.World, glm::inverse(s.World.GetWorldTransform(entity)), camera.GetProjectionMatrix());
        });
        if (s.UIReady)
        {
            if (!s.UI.BeginFrame()) { Fail("Could not begin runtime UI frame."); return; }
            OnGameUI();
            if (!s.UI.EndFrame()) { Fail("Could not end runtime UI frame."); return; }
        }
        if (!s.Render.EndFrame()) Fail("Could not present frame.");
    }

    void RuntimeApplication::OnShutdown() noexcept
    {
        if (!m_Impl) return;
        auto& s = *m_Impl;
        if (s.Started) { OnGameStop(); s.Started = false; }
        s.Audio.Shutdown();
        s.Physics.Shutdown();
        ClearBindings();
        s.World.Clear();
        s.Resources.Shutdown();
        s.UI.Shutdown();
        s.Render.Destroy();
        s.Projects.CloseProject();
        s.Initialized = false;
    }
}
