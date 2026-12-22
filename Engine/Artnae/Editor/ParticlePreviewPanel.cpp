#include "ParticlePreviewPanel.h"

#include "EditorDock.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace Artnae::Editor
{
    namespace
    {
        ImU32 ParticleColor(const Math::Vector4& color) noexcept
        {
            return IM_COL32(
                static_cast<int>(std::clamp(color.r, 0.0f, 1.0f) * 255.0f),
                static_cast<int>(std::clamp(color.g, 0.0f, 1.0f) * 255.0f),
                static_cast<int>(std::clamp(color.b, 0.0f, 1.0f) * 255.0f),
                static_cast<int>(std::clamp(color.a, 0.0f, 1.0f) * 255.0f));
        }
    }

    void ParticlePreviewPanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        ApplyPanelRedock(*this);
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            return;
        }
        if (!context.ActiveScene)
        {
            ImGui::TextUnformatted("Open a scene to preview particle emitters.");
            ImGui::End();
            return;
        }
        if (m_Scene != context.ActiveScene)
        {
            m_Particles.Reset();
            m_Scene = context.ActiveScene;
        }
        m_Particles.Update(*context.ActiveScene, context.DeltaSeconds);

        std::size_t particleCount = 0;
        auto& registry = context.ActiveScene->GetRegistry();
        registry.Each<ParticleEmitterComponent>([&](Entity entity, ParticleEmitterComponent&) {
            particleCount += m_Particles.GetParticles(entity).size();
        });
        ImGui::Text("Live particles: %zu", particleCount);
        ImGui::TextDisabled("Preview plane uses particle X/Y coordinates.");
        ImGui::Separator();
        ImGui::BeginChild("##particle_canvas", ImVec2{0.0f, 0.0f}, true);
        const ImVec2 minimum = ImGui::GetWindowPos();
        const ImVec2 maximum{minimum.x + ImGui::GetWindowSize().x,
            minimum.y + ImGui::GetWindowSize().y};
        const ImVec2 center{(minimum.x + maximum.x) * 0.5f, (minimum.y + maximum.y) * 0.5f};
        ImDrawList* draw = ImGui::GetWindowDrawList();
        draw->PushClipRect(minimum, maximum, true);
        draw->AddLine(ImVec2{minimum.x, center.y}, ImVec2{maximum.x, center.y}, IM_COL32(85, 90, 96, 180));
        draw->AddLine(ImVec2{center.x, minimum.y}, ImVec2{center.x, maximum.y}, IM_COL32(85, 90, 96, 180));
        const float scale = std::max(12.0f, std::min(maximum.x - minimum.x, maximum.y - minimum.y) * 0.22f);
        registry.Each<ParticleEmitterComponent>([&](Entity entity, ParticleEmitterComponent&) {
            for (const Particle& particle : m_Particles.GetParticles(entity))
            {
                const ImVec2 position{center.x + particle.Position.x * scale,
                    center.y - particle.Position.y * scale};
                if (position.x < minimum.x || position.x > maximum.x ||
                    position.y < minimum.y || position.y > maximum.y)
                    continue;
                draw->AddCircleFilled(position,
                    std::clamp(particle.Size * scale, 2.0f, 14.0f), ParticleColor(particle.Color));
            }
        });
        draw->PopClipRect();
        ImGui::EndChild();
        ImGui::End();
    }
}
