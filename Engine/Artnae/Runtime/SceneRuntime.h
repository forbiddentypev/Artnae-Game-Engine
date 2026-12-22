#pragma once

#include <Physics/Physics.h>
#include <Particles/Particles.h>
#include <Navigation/Navigation.h>
#include <Renderer/Renderer.h>
#include <Resources/Resources.h>
#include <Scene/Scene.h>

#include <filesystem>
#include <memory>
#include <string>

namespace Artnae
{
    struct RuntimeOptions
    {
        float FixedSeconds = 1.0f / 60.0f;
        bool Audio = true;
        bool RequireAudio = false;
        bool UI = false;
    };

    // Owns runtime bindings and services for a borrowed scene and renderer.
    class SceneRuntime
    {
    public:
        SceneRuntime();
        ~SceneRuntime();
        SceneRuntime(const SceneRuntime&) = delete;
        SceneRuntime& operator=(const SceneRuntime&) = delete;
        bool Initialize(Scene& scene, Renderer& renderer, AssetRegistry& assets,
            const std::filesystem::path& root, RuntimeOptions options, std::string* error = nullptr);
        void Shutdown() noexcept;
        bool StepFixed(float seconds, std::string* error = nullptr);
        bool Update(float seconds, std::string* error = nullptr);
        void SetPaused(bool paused);
        void Draw(int width, int height);
        [[nodiscard]] PhysicsWorld& GetPhysics() noexcept;
        [[nodiscard]] ParticleSystem& GetParticles() noexcept;
        [[nodiscard]] NavigationGrid& GetNavigation() noexcept;
        [[nodiscard]] ResourceManager& GetResources() noexcept;
    private:
        bool SyncRenderables(std::string& error);
        void ClearBindings() noexcept;
        struct Impl;
        std::unique_ptr<Impl> m_Impl;
    };
}
