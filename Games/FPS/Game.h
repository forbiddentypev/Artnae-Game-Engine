#pragma once
#include <Runtime/Runtime.h>
#include <imgui.h>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <cmath>
#include <cstdio>
#include <vector>
#include <filesystem>
#include <iostream>

inline Artnae::AssetId GameAsset(int n)
{
    char id[64];
    std::snprintf(id, sizeof(id), "00000000-0000-4000-8000-%012d", n);
    return Artnae::AssetId::Parse(id).value();
}
class GameBase : public Artnae::RuntimeApplication
{
public:
    explicit GameBase(std::filesystem::path project, const char* title)
        : RuntimeApplication(std::move(project), {.Title=title, .Width=1000, .Height=700, .OpenGL=true},
              {.Audio=true, .UI=true}) {}
    void EnableSmoke() { m_Smoke=true; }
    bool SmokePassed() const { return VerifySmoke(); }
protected:
    bool IsSmoke() const { return m_Smoke; }
    virtual bool VerifySmoke() const { return true; }
    virtual void UpdateControls(float) {}
    void OnGameUpdate(float dt) final
    {
        UpdateControls(dt);
        if (m_Smoke && (m_Elapsed+=dt)>1.5f) Close();
    }
    Artnae::Entity Spawn(const char* name, glm::vec3 position, glm::vec3 scale, int material)
    {
        auto& scene = GetScene();
        auto entity = scene.CreateEntity(name);
        auto& r = scene.GetRegistry();
        auto& t = r.Get<Artnae::Transform>(entity);
        t.Position = position; t.Scale = scale;
        r.Emplace<Artnae::RenderableComponent>(entity,
            Artnae::RenderableComponent{GameAsset(1), GameAsset(material)});
        return entity;
    }
    Artnae::Transform& TransformOf(Artnae::Entity e) { return GetScene().GetRegistry().Get<Artnae::Transform>(e); }
    void Visible(Artnae::Entity e, bool visible)
    { GetScene().GetRegistry().Get<Artnae::RenderableComponent>(e).Visible = visible; }
    void LookAt(Artnae::Entity e, glm::vec3 eye, glm::vec3 target)
    {
        auto& t = TransformOf(e);
        t.Position = eye;
        t.Rotation = glm::quat_cast(glm::inverse(glm::lookAt(eye, target, glm::vec3(0,1,0))));
    }
    bool Pressed(Artnae::KeyCode key) const { return GetInput().WasKeyPressedThisFrame(key); }
    bool Down(Artnae::KeyCode key) const { return GetInput().IsKeyDown(key); }
    void PrepareSound()
    {
        if (!m_Sound)
        {
            m_Sound = GetScene().CreateEntity("Sound");
            auto& source = GetScene().GetRegistry().Emplace<Artnae::AudioSourceComponent>(m_Sound);
            source.Clip = GameAsset(6); source.Spatial = false; source.Volume = 0.35f;
        }
    }
    void Sound()
    {
        PrepareSound();
        GetScene().GetRegistry().Get<Artnae::AudioSourceComponent>(m_Sound).Play();
    }
    void Hud(const char* line, const char* help)
    {
        ImGui::SetNextWindowPos(ImVec2(12,12), ImGuiCond_Always);
        ImGui::Begin("Status", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing);
        ImGui::TextUnformatted(line); ImGui::TextUnformatted(help); ImGui::End();
    }
private:
    Artnae::Entity m_Sound;
    bool m_Smoke=false;
    float m_Elapsed=0;
};
template<class T> int RunGame(int argc, char** argv)
{
    std::filesystem::path project = GAME_PROJECT_FILE;
    bool smoke=false;
    for (int i=1;i<argc;++i)
        if (std::string_view(argv[i])=="--smoke") smoke=true;
        else project=argv[i];
    T game(project);
    if (smoke) game.EnableSmoke();
    if (!game.Run() || !game.IsSuccessful()) return 1;
    if (smoke && !game.SmokePassed()) { std::cerr << "Gameplay smoke check failed.\n"; return 1; }
    if (smoke) std::cout << "Gameplay smoke check passed.\n";
    return 0;
}
