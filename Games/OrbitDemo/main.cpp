#include <Runtime/Runtime.h>

#include <charconv>
#include <filesystem>
#include <iostream>
#include <string_view>

class OrbitGame final : public Artnae::RuntimeApplication
{
public:
    OrbitGame(std::filesystem::path project, int frames)
        : RuntimeApplication(std::move(project), {.Title="Artnae Orbit Demo", .Width=960, .Height=640, .OpenGL=true},
              {.Audio=true, .RequireAudio=true}),
          m_FrameLimit(frames) {}
    [[nodiscard]] bool Verified() const noexcept { return m_Contact && m_Fell && m_Animated; }
protected:
    bool OnGameStart(std::string& error) override
    {
        const auto player = GetScene().FindEntityByName("Player");
        const auto camera = GetScene().FindEntityByName("Camera");
        if (!player || !camera) { error = "Demo scene is missing the player or camera."; return false; }
        const auto beacon = GetScene().FindEntityByName("Beacon");
        if (!beacon) { error = "Demo scene is missing the beacon."; return false; }
        m_Player = *player; m_Camera = *camera; m_Beacon = *beacon;
        if (!GetScene().GetRegistry().Has<Artnae::AudioSourceComponent>(m_Player))
        { error = "Demo player is missing its audio source."; return false; }
        GetScene().GetRegistry().Get<Artnae::AudioSourceComponent>(m_Player).Play();
        return true;
    }
    void OnGameFixedUpdate(float) override
    {
        const auto& input = GetInput();
        Artnae::Math::Vector3 velocity;
        if (!GetPhysics().GetLinearVelocity(m_Player, velocity)) return;
        velocity.x = 4.0f * (int(input.IsKeyDown(Artnae::KeyCode::D)) - int(input.IsKeyDown(Artnae::KeyCode::A)));
        velocity.z = 4.0f * (int(input.IsKeyDown(Artnae::KeyCode::S)) - int(input.IsKeyDown(Artnae::KeyCode::W)));
        (void)GetPhysics().SetLinearVelocity(m_Player, velocity);
    }
    void OnGameUpdate(float) override
    {
        auto& registry = GetScene().GetRegistry();
        const auto& player = registry.Get<Artnae::Transform>(m_Player).Position;
        m_Fell |= player.y < 1.9f;
        if (registry.Has<Artnae::AnimatorComponent>(m_Beacon))
            m_Animated |= registry.Get<Artnae::AnimatorComponent>(m_Beacon).Time > 0;
        auto& camera = registry.Get<Artnae::Transform>(m_Camera).Position;
        camera.x = player.x; camera.z = player.z + 10.0f;
        if (m_FrameLimit > 0 && ++m_Frames >= m_FrameLimit) Close();
    }
    void OnCollision(const Artnae::CollisionEvent& event) override
    {
        if (event.Began && (event.First == m_Player || event.Second == m_Player))
        {
            m_Contact = true;
            GetScene().GetRegistry().Get<Artnae::AudioSourceComponent>(m_Player).Play();
        }
    }
private:
    Artnae::Entity m_Player, m_Camera, m_Beacon;
    int m_FrameLimit = 0, m_Frames = 0;
    bool m_Contact = false, m_Fell = false, m_Animated = false;
};

int main(int argc, char** argv)
{
    std::filesystem::path project = ORBIT_PROJECT_FILE;
    int frames = 0;
    bool verify = false;
    for (int i = 1; i < argc; ++i)
    {
        if (std::string_view(argv[i]) == "--verify") verify = true;
        else if (std::string_view(argv[i]) == "--frames" && i + 1 < argc)
        {
            const std::string_view value(argv[++i]);
            const auto result = std::from_chars(value.data(), value.data() + value.size(), frames);
            if (result.ec != std::errc{} || result.ptr != value.data() + value.size() || frames <= 0) return 2;
        }
        else project = argv[i];
    }
    if (verify && frames == 0) frames = 1200;
    OrbitGame game(project, frames);
    if (!game.Run() || !game.IsSuccessful()) return 1;
    if (verify && !game.Verified()) { std::cerr << "Demo verification failed.\n"; return 1; }
    if (verify) std::cout << "Verified player fall, collision and animation.\n";
    return 0;
}
