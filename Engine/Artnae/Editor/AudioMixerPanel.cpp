#include "AudioMixerPanel.h"

#include "EditorDock.h"
#include "EditorSelection.h"

#include <Audio/Audio.h>
#include <imgui.h>

#include <cfloat>
#include <string>

namespace Artnae::Editor
{
    void AudioMixerPanel::Render(PanelContext& context)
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
            ImGui::TextUnformatted("Open or create a scene to mix its audio sources.");
            ImGui::End();
            return;
        }

        auto& registry = context.ActiveScene->GetRegistry();
        std::size_t sourceCount = 0;
        registry.Each<AudioSourceComponent>([&](Entity, AudioSourceComponent&) { ++sourceCount; });
        ImGui::Text("Scene sources: %zu", sourceCount);
        if (sourceCount == 0)
        {
            ImGui::TextDisabled("Add an Audio Source component in the Inspector to begin.");
            ImGui::End();
            return;
        }

        constexpr ImGuiTableFlags flags = ImGuiTableFlags_BordersInnerH |
            ImGuiTableFlags_RowBg | ImGuiTableFlags_Resizable | ImGuiTableFlags_ScrollY;
        if (ImGui::BeginTable("##audio_sources", 5, flags))
        {
            ImGui::TableSetupColumn("Entity", ImGuiTableColumnFlags_WidthStretch, 1.2f);
            ImGui::TableSetupColumn("Clip", ImGuiTableColumnFlags_WidthStretch, 1.6f);
            ImGui::TableSetupColumn("Volume", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableSetupColumn("Pitch", ImGuiTableColumnFlags_WidthStretch, 0.8f);
            ImGui::TableSetupColumn("Playback", ImGuiTableColumnFlags_WidthStretch, 1.1f);
            ImGui::TableHeadersRow();
            registry.Each<AudioSourceComponent>([&](Entity entity, AudioSourceComponent& source) {
                ImGui::PushID(static_cast<int>(entity.GetIndex()));
                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                const std::string name = GetEntityDisplayName(*context.ActiveScene, entity);
                ImGui::TextUnformatted(name.c_str());
                ImGui::TableSetColumnIndex(1);
                const AssetRecord* clip = context.Assets ? context.Assets->Find(source.Clip) : nullptr;
                const std::string clipName = clip ? clip->RelativePath.filename().string()
                    : (source.Clip.IsValid() ? source.Clip.ToString() : "Unassigned");
                ImGui::TextUnformatted(clipName.c_str());
                ImGui::TableSetColumnIndex(2);
                ImGui::SetNextItemWidth(-FLT_MIN);
                ImGui::SliderFloat("##volume", &source.Volume, 0.0f, 2.0f, "%.2f");
                ImGui::TableSetColumnIndex(3);
                ImGui::SetNextItemWidth(-FLT_MIN);
                ImGui::SliderFloat("##pitch", &source.Pitch, 0.1f, 3.0f, "%.2f");
                ImGui::TableSetColumnIndex(4);
                if (ImGui::SmallButton("Play")) source.Play();
                ImGui::SameLine();
                if (ImGui::SmallButton("Pause")) source.Pause();
                ImGui::SameLine();
                if (ImGui::SmallButton("Stop")) source.Stop();
                ImGui::PopID();
            });
            ImGui::EndTable();
        }
        ImGui::End();
    }
}
