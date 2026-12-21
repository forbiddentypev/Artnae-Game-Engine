#include "Game.h"
#include <algorithm>
#include <deque>
#include <random>
#include <array>

class Snake final : public GameBase
{
    struct Cell { int X, Z; bool operator==(const Cell&) const = default; };
public:
    explicit Snake(std::filesystem::path p) : GameBase(std::move(p), "Artnae Snake") {}
protected:
    bool VerifySmoke() const override { return m_Lost && m_Body.size()==3; }
    bool OnGameStart(std::string& error) override
    {
        PrepareSound();
        auto camera = GetScene().FindEntityByName("Camera");
        if (!camera) { error = "Missing camera"; return false; }
        for (int i=0; i<60; ++i) m_Segments.push_back(Spawn("Segment", {0,0.25f,0}, {.9f,.45f,.9f}, i ? 3 : 4));
        m_Food = Spawn("Food", {0,.3f,0}, {.75f,.6f,.75f}, 5);
        Reset(); return true;
    }
    void UpdateControls(float) override
    {
        using K = Artnae::KeyCode;
        if (Pressed(K::R) && m_Lost) Reset();
        if (m_Lost || m_TurnQueued) return;
        Cell d = m_Direction;
        if (Pressed(K::W) || Pressed(K::Up)) d={0,-1};
        else if (Pressed(K::S) || Pressed(K::Down)) d={0,1};
        else if (Pressed(K::A) || Pressed(K::Left)) d={-1,0};
        else if (Pressed(K::D) || Pressed(K::Right)) d={1,0};
        if (d.X != -m_Direction.X || d.Z != -m_Direction.Z)
        { if (!(d == m_Direction)) { m_Next=d; m_TurnQueued=true; } }
    }
    void OnGameFixedUpdate(float dt) override
    {
        if (m_Lost) return;
        m_Clock += dt;
        if (m_Clock < .16f) return;
        m_Clock -= .16f; m_Direction=m_Next; m_TurnQueued=false;
        Cell head{m_Body.front().X+m_Direction.X, m_Body.front().Z+m_Direction.Z};
        bool eat = head == m_FoodCell;
        if (head.X < -6 || head.X > 6 || head.Z < -6 || head.Z > 6)
        { m_Lost=true; return; }
        const auto end = m_Body.end() - (eat ? 0 : 1);
        if (std::find(m_Body.begin(), end, head) != end) { m_Lost=true; return; }
        m_Body.push_front(head);
        if (eat && m_Body.size() < m_Segments.size()) { Sound(); PlaceFood(); }
        else m_Body.pop_back();
        UpdateVisuals();
    }
    void OnGameUI() override
    {
        const auto score = int(m_Body.size())-3;
        const auto text = std::string("Snake   Score: ") + std::to_string(score) + (m_Lost ? "   Game over" : "");
        Hud(text.c_str(), "WASD / arrows to turn    R to restart after a crash");
    }
private:
    void Reset()
    {
        m_Body={{0,0},{-1,0},{-2,0}}; m_Direction=m_Next={1,0};
        m_Lost=false; m_TurnQueued=false; m_Clock=0; PlaceFood(); UpdateVisuals();
    }
    void PlaceFood()
    {
        std::uniform_int_distribution<int> cell(-6,6);
        for (int i=0; i<500; ++i)
        {
            Cell c{cell(m_Rng),cell(m_Rng)};
            if (std::find(m_Body.begin(),m_Body.end(),c)==m_Body.end()) { m_FoodCell=c; break; }
        }
        TransformOf(m_Food).Position={float(m_FoodCell.X),.3f,float(m_FoodCell.Z)};
    }
    void UpdateVisuals()
    {
        for (std::size_t i=0;i<m_Segments.size();++i)
        {
            Visible(m_Segments[i],i<m_Body.size());
            if (i<m_Body.size()) TransformOf(m_Segments[i]).Position={float(m_Body[i].X),.25f,float(m_Body[i].Z)};
        }
    }
    std::deque<Cell> m_Body;
    std::vector<Artnae::Entity> m_Segments;
    Artnae::Entity m_Food;
    Cell m_Direction{1,0}, m_Next{1,0}, m_FoodCell{};
    std::mt19937 m_Rng{42};
    float m_Clock=0;
    bool m_Lost=false, m_TurnQueued=false;
};
int main(int argc,char** argv) { return RunGame<Snake>(argc,argv); }
