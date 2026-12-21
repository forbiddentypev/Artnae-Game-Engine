#include "Game.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <array>
#include <limits>
class FPS final : public GameBase
{
public:
    explicit FPS(std::filesystem::path p) : GameBase(std::move(p), "Artnae FPS Explorer") {}
protected:
    bool VerifySmoke() const override { return m_Collected>=1; }
    bool OnGameStart(std::string& error) override
    {
        PrepareSound();
        auto camera=GetScene().FindEntityByName("Camera");
        if (!camera) { error="Missing camera"; return false; }
        m_Camera=*camera;
        for (int i=0;i<8;++i)
        {
            const glm::vec3 p{float((i%4)*5-7),1.1f,float((i/4)*12-8)};
            m_Targets.push_back(Spawn("Beacon",p,{.65f,1.4f,.65f},5));
        }
        for (int i=0;i<4;++i)
        {
            glm::vec3 p{float((i%2)*10-5),1.f,float((i/2)*8-1)};
            Spawn("Pillar",p,{1,2,1},3); m_Pillars.push_back(p);
        }
        auto* window=static_cast<SDL_Window*>(GetWindow().GetNativeHandle());
        m_Captured=SDL_SetWindowRelativeMouseMode(window,true);
        if (IsSmoke())
        {
            m_Captured=true;
            m_Pos={0,1.6f,0};
            const auto d=glm::normalize(TransformOf(m_Targets.front()).Position-m_Pos);
            m_Yaw=std::atan2(-d.x,-d.z); m_Pitch=std::asin(d.y);
        }
        UpdateCamera(); return true;
    }
    void UpdateControls(float) override
    {
        auto* window=static_cast<SDL_Window*>(GetWindow().GetNativeHandle());
        if (Pressed(Artnae::KeyCode::Escape))
            m_Captured=SDL_SetWindowRelativeMouseMode(window,!m_Captured) ? !m_Captured : m_Captured;
        float dx=0,dy=0; SDL_GetRelativeMouseState(&dx,&dy);
        if (m_Captured)
        {
            m_Yaw-=dx*.0025f; m_Pitch=std::clamp(m_Pitch-dy*.0025f,-1.45f,1.45f);
        }
        UpdateCamera();
        if (Pressed(Artnae::KeyCode::R) && m_Collected==int(m_Targets.size()))
        {
            m_Collected=0; m_Taken.fill(false); m_Focus=-1; m_Hold=0;
            for (auto e:m_Targets) Visible(e,true);
            m_Pos={0,1.6f,13};
        }
    }
    void OnGameFixedUpdate(float dt) override
    {
        if (!m_Captured) return;
        const glm::vec3 forward{-std::sin(m_Yaw),0,-std::cos(m_Yaw)};
        const glm::vec3 right{std::cos(m_Yaw),0,-std::sin(m_Yaw)};
        glm::vec3 move=forward*(float(Down(Artnae::KeyCode::W))-float(Down(Artnae::KeyCode::S)))+
            right*(float(Down(Artnae::KeyCode::D))-float(Down(Artnae::KeyCode::A)));
        if (glm::length(move)>0) move=glm::normalize(move)*dt*5.f;
        auto tryMove=[&](glm::vec3 next)
        {
            next.x=std::clamp(next.x,-11.5f,11.5f); next.z=std::clamp(next.z,-13.5f,13.5f);
            for (auto p:m_Pillars)
                if (std::abs(next.x-p.x)<.8f && std::abs(next.z-p.z)<.8f) return;
            m_Pos=next;
        };
        tryMove(m_Pos+glm::vec3(move.x,0,0)); tryMove(m_Pos+glm::vec3(0,0,move.z));
        const glm::vec3 direction=glm::normalize(glm::vec3(-std::sin(m_Yaw)*std::cos(m_Pitch),
            std::sin(m_Pitch),-std::cos(m_Yaw)*std::cos(m_Pitch)));
        int focused=-1;
        for (std::size_t i=0;i<m_Targets.size();++i)
        {
            if (m_Taken[i]) continue;
            auto delta=TransformOf(m_Targets[i]).Position-m_Pos;
            const float distance=glm::length(delta);
            if (distance<12 && distance>.01f && glm::dot(delta/distance,direction)>.995f)
            { focused=int(i); break; }
        }
        if (focused!=m_Focus) { m_Focus=focused; m_Hold=0; }
        if (focused>=0 && (m_Hold+=dt)>.65f)
        {
            m_Taken[focused]=true; Visible(m_Targets[focused],false); ++m_Collected; Sound(); m_Focus=-1; m_Hold=0;
        }
        UpdateCamera();
    }
    void OnGameUI() override
    {
        auto text="Beacons: "+std::to_string(m_Collected)+"/"+std::to_string(m_Targets.size());
        Hud(text.c_str(),"WASD move   Mouse look   Hold gaze to collect   Esc release mouse");
        const auto size=ImGui::GetIO().DisplaySize;
        const ImVec2 c{size.x*.5f,size.y*.5f};
        auto* draw=ImGui::GetForegroundDrawList();
        draw->AddCircle(c,5,IM_COL32(255,255,255,255),20,1.5f);
        if (m_Focus>=0) draw->AddCircle(c,8+8*m_Hold/.65f,IM_COL32(80,240,140,255),24,2);
    }
    void OnGameStop() noexcept override
    { SDL_SetWindowRelativeMouseMode(static_cast<SDL_Window*>(GetWindow().GetNativeHandle()),false); }
private:
    void UpdateCamera()
    {
        auto& t=TransformOf(m_Camera);
        t.Position=m_Pos;
        t.Rotation=glm::angleAxis(m_Yaw,glm::vec3(0,1,0))*glm::angleAxis(m_Pitch,glm::vec3(1,0,0));
    }
    Artnae::Entity m_Camera;
    glm::vec3 m_Pos{0,1.6f,13};
    std::vector<Artnae::Entity> m_Targets;
    std::vector<glm::vec3> m_Pillars;
    std::array<bool,8> m_Taken{};
    float m_Yaw=0,m_Pitch=0,m_Hold=0;
    int m_Focus=-1,m_Collected=0;
    bool m_Captured=false;
};
int main(int argc,char** argv) { return RunGame<FPS>(argc,argv); }
