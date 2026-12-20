#pragma once

#include <Resources/ResourceManager.h>
#include <Scene/Scene.h>

#include <memory>
#include <string>

namespace Artnae
{
    enum class AudioPlayback { Stopped, Playing, Paused };

    struct AudioSourceComponent
    {
        AssetId Clip;
        float Volume = 1.0f;
        float Pitch = 1.0f;
        bool Loop = false;
        bool Spatial = true;
        float ReferenceDistance = 1.0f;
        float MaxDistance = 100.0f;
        float Rolloff = 1.0f;
        AudioPlayback Playback = AudioPlayback::Stopped;
        void Play() noexcept { Playback = AudioPlayback::Playing; }
        void Pause() noexcept { Playback = AudioPlayback::Paused; }
        void Stop() noexcept { Playback = AudioPlayback::Stopped; }
    };

    struct AudioListenerComponent { bool Primary = true; };

    // Owns the OpenAL device, context, buffers and scene sources.
    class AudioSystem
    {
    public:
        AudioSystem();
        ~AudioSystem();
        AudioSystem(const AudioSystem&) = delete;
        AudioSystem& operator=(const AudioSystem&) = delete;
        bool Initialize(std::string* error = nullptr);
        void Shutdown() noexcept;
        void SetPaused(bool paused);
        bool Update(Scene& scene, ResourceManager& resources, std::string* error = nullptr);
        static void RegisterSerializers();
    private:
        struct Impl;
        std::unique_ptr<Impl> m_Impl;
    };
}
