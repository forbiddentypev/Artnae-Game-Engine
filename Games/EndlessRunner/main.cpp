#include "Game.h"
#include <array>
#include <algorithm>
class EndlessRunner final : public GameBase
{
public:
    explicit EndlessRunner(std::filesystem::path p) : GameBase(std::move(p), "Artnae Endless Runner") {}
protected:
    bool VerifySmoke() const override { return m_Lost && m_Distance>0; }
    bool OnGameStart(std::string& error) override
    {
        PrepareSound();
        auto camera=GetScene().FindEntityByName("Camera");
        if (!camera) { error="Missing camera"; return false; }
        LookAt(*camera,{7,5,10},{0,0,-5});
        m_Player=Spawn("Runner",{0,.55f,0},{.8f,1.1f,.8f},4);
        for (int i=0;i<5;++i) m_Obstacles.push_back(Spawn("Obstacle",{0,.55f,-8.f-i*9.f},{1,1.1f,1},5));
        for (int i=0;i<14;++i) m_Markers.push_back(Spawn("Marker",{-2,.02f,3.f-i*2.f},{.12f,.03f,.7f},3));
        return true;
    }
    void UpdateControls(float) override
    {
        if (Pressed(Artnae::KeyCode::R) && m_Lost)
        {
            m_Lost=false; m_Distance=0; m_Velocity=0; m_Jump=false;
            TransformOf(m_Player).Position.y=.55f;
            for (std::size_t i=0;i<m_Obstacles.size();++i) TransformOf(m_Obstacles[i]).Position.z=-8.f-float(i)*9.f;
        }
        if (Pressed(Artnae::KeyCode::Space) || Pressed(Artnae::KeyCode::W)) m_Jump=true;
    }
    void OnGameFixedUpdate(float dt) override
    {
        if (m_Lost) { m_Jump=false; return; }
        auto& player=TransformOf(m_Player).Position;
        if (m_Jump && player.y <= .551f) { m_Velocity=6.5f; Sound(); }
        m_Jump=false;
        m_Velocity-=17.f*dt; player.y=std::max(.55f,player.y+m_Velocity*dt);
        if (player.y<=.55f) m_Velocity=0;
        const float speed=7.f+std::min(m_Distance/150.f,5.f);
        m_Distance+=speed*dt;
        for (auto e:m_Obstacles)
        {
            auto& z=TransformOf(e).Position.z; z+=speed*dt;
            if (z>5) z-=45;
            if (std::abs(z)<.85f && player.y < 1.5f) { m_Lost=true; Sound(); }
        }
        for (auto e:m_Markers)
        {
            auto& z=TransformOf(e).Position.z; z+=speed*dt;
            if (z>5) z-=28;
        }
    }
    void OnGameUI() override
    {
        const auto text="Distance: "+std::to_string(int(m_Distance))+(m_Lost ? "   Game over" : "");
        Hud(text.c_str(),"Space / W to jump    R to restart");
    }
private:
    Artnae::Entity m_Player;
    std::vector<Artnae::Entity> m_Obstacles,m_Markers;
    float m_Velocity=0,m_Distance=0;
    bool m_Jump=false,m_Lost=false;
};
int main(int argc,char** argv) { return RunGame<EndlessRunner>(argc,argv); }
