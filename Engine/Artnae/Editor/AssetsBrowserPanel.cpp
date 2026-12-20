#include "AssetsBrowserPanel.h"
#include "CodeEditorPanel.h"
#include "Editor.h"

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace Artnae::Editor
{
    namespace
    {
        bool ContainsIgnoreCase(std::string_view text, std::string_view filter)
        {
            return std::search(text.begin(), text.end(), filter.begin(), filter.end(),
                [](unsigned char left, unsigned char right) {
                    return std::tolower(left) == std::tolower(right);
                }) != text.end();
        }

        const char* TypeName(AssetType type) noexcept
        {
            switch (type)
            {
                case AssetType::Scene: return "Scene";
                case AssetType::Shader: return "Shader";
                case AssetType::Material: return "Material";
                case AssetType::Texture: return "Texture";
                case AssetType::Model: return "Model";
                case AssetType::Audio: return "Audio";
                case AssetType::Font: return "Font";
                case AssetType::Script: return "Script";
                default: return "File";
            }
        }

        void CopyToBuffer(char* buffer, std::size_t bufferSize, const std::string& value)
        {
            if (!buffer || bufferSize == 0)
                return;
            const std::size_t length = std::min(value.size(), bufferSize - 1);
            std::copy_n(value.data(), length, buffer);
            buffer[length] = '\0';
        }

        void LogWarnings(
            const AssetRegistry& registry,
            std::vector<std::string>* consoleMessages)
        {
            if (!consoleMessages)
                return;
            for (const std::string& warning : registry.GetWarnings())
            {
                if (std::find(consoleMessages->begin(), consoleMessages->end(), warning) ==
                    consoleMessages->end())
                {
                    consoleMessages->push_back(warning);
                }
            }
        }
    }

    void AssetsBrowserPanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        if (!ImGui::Begin(GetName()))
        {
            ImGui::End();
            return;
        }
        if (!context.Assets || !context.Assets->IsInitialized())
        {
            ImGui::TextUnformatted("No project asset registry.");
            ImGui::End();
            return;
        }

        AssetRegistry& registry = *context.Assets;
        const std::filesystem::path& root = registry.GetRoot();
        ImGui::TextWrapped("%s", root.string().c_str());
        if (!context.ActiveProject)
            ImGui::TextDisabled("Transient asset root mode (rename/move disabled).");
        ImGui::InputText("Filter", m_Filter, sizeof(m_Filter));
        ImGui::Separator();

        std::vector<const AssetRecord*> records;
        records.reserve(registry.GetRecords().size());
        for (const AssetRecord& record : registry.GetRecords())
            records.push_back(&record);
        std::sort(records.begin(), records.end(), [](const AssetRecord* left, const AssetRecord* right) {
            return left->RelativePath.generic_string() < right->RelativePath.generic_string();
        });

        for (const AssetRecord* record : records)
        {
            const std::string relativePath = record->RelativePath.generic_string();
            if (!ContainsIgnoreCase(relativePath, m_Filter))
                continue;
            ImGui::PushID(relativePath.c_str());
            const bool selected = m_SelectedAsset == record->Id;
            if (ImGui::Selectable(relativePath.c_str(), selected))
            {
                m_SelectedAsset = record->Id;
                CopyToBuffer(m_RenameBuffer, sizeof(m_RenameBuffer),
                    record->RelativePath.filename().generic_string());
                CopyToBuffer(m_MoveBuffer, sizeof(m_MoveBuffer), relativePath);
                m_BufferAsset = record->Id;
            }
            const bool openRequested = ImGui::IsItemHovered() &&
                ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) &&
                context.Owner && CodeEditorPanel::IsSupportedSourcePath(record->RelativePath);
            if (ImGui::IsItemHovered())
            {
                ImGui::SetTooltip("%s | %llu bytes\nGUID: %s",
                    TypeName(record->Type),
                    static_cast<unsigned long long>(record->Size),
                    record->Id.ToString().c_str());
            }
            ImGui::SameLine();
            ImGui::TextDisabled("%s", record->Id.ToString().c_str());
            if (openRequested)
            {
                std::string error;
                if (!context.Owner->OpenSourceFile(root / record->RelativePath, &error) &&
                    context.ConsoleMessages && !error.empty())
                {
                    context.ConsoleMessages->push_back(error);
                }
            }
            ImGui::PopID();
        }

        const AssetRecord* selected = registry.Find(m_SelectedAsset);
        if (!selected)
        {
            m_SelectedAsset = {};
            m_BufferAsset = {};
            ImGui::End();
            return;
        }

        if (m_BufferAsset != selected->Id)
        {
            CopyToBuffer(m_RenameBuffer, sizeof(m_RenameBuffer),
                selected->RelativePath.filename().generic_string());
            CopyToBuffer(m_MoveBuffer, sizeof(m_MoveBuffer),
                selected->RelativePath.generic_string());
            m_BufferAsset = selected->Id;
        }

        ImGui::Separator();
        ImGui::Text("Path: %s", selected->RelativePath.generic_string().c_str());
        ImGui::Text("GUID: %s", selected->Id.ToString().c_str());
        ImGui::Text("Type: %s | %llu bytes | Dependencies: %zu",
            TypeName(selected->Type),
            static_cast<unsigned long long>(selected->Size),
            selected->Dependencies.size());

        if (!context.ActiveProject)
        {
            ImGui::TextDisabled("Rename and move require an active project (.art file).");
            ImGui::End();
            return;
        }

        const AssetId selectedId = selected->Id;
        ImGui::SetNextItemWidth(220.0f);
        ImGui::InputText("Rename", m_RenameBuffer, sizeof(m_RenameBuffer));
        ImGui::SameLine();
        if (ImGui::Button("Rename Asset"))
        {
            const std::filesystem::path oldRelative = selected->RelativePath;
            const std::filesystem::path oldAbsolute = root / oldRelative;
            std::string error;
            if (!registry.RenameAsset(selectedId, m_RenameBuffer, &error))
            {
                if (context.ConsoleMessages && !error.empty())
                    context.ConsoleMessages->push_back(error);
            }
            else
            {
                const AssetRecord* updated = registry.Find(selectedId);
                CodeEditorPanel* codeEditor = context.Owner ? context.Owner->GetCodeEditorPanel() : nullptr;
                if (updated && codeEditor)
                {
                    std::string moveError;
                    if (!codeEditor->HandlePathMoved(
                            oldAbsolute, root / updated->RelativePath, &moveError) &&
                        context.ConsoleMessages && !moveError.empty())
                    {
                        context.ConsoleMessages->push_back(moveError);
                    }
                }
                if (updated)
                {
                    CopyToBuffer(m_RenameBuffer, sizeof(m_RenameBuffer),
                        updated->RelativePath.filename().generic_string());
                    CopyToBuffer(m_MoveBuffer, sizeof(m_MoveBuffer),
                        updated->RelativePath.generic_string());
                    if (context.ConsoleMessages)
                    {
                        context.ConsoleMessages->push_back("Renamed asset " +
                            oldRelative.generic_string() + " to " +
                            updated->RelativePath.generic_string() + ".");
                    }
                }
                LogWarnings(registry, context.ConsoleMessages);
            }
        }

        ImGui::SetNextItemWidth(220.0f);
        ImGui::InputText("Move To", m_MoveBuffer, sizeof(m_MoveBuffer));
        ImGui::SameLine();
        if (ImGui::Button("Move Asset"))
        {
            const std::filesystem::path oldRelative = selected->RelativePath;
            const std::filesystem::path oldAbsolute = root / oldRelative;
            std::string error;
            if (!registry.MoveAsset(selectedId, m_MoveBuffer, &error))
            {
                if (context.ConsoleMessages && !error.empty())
                    context.ConsoleMessages->push_back(error);
            }
            else
            {
                const AssetRecord* updated = registry.Find(selectedId);
                CodeEditorPanel* codeEditor = context.Owner ? context.Owner->GetCodeEditorPanel() : nullptr;
                if (updated && codeEditor)
                {
                    std::string moveError;
                    if (!codeEditor->HandlePathMoved(
                            oldAbsolute, root / updated->RelativePath, &moveError) &&
                        context.ConsoleMessages && !moveError.empty())
                    {
                        context.ConsoleMessages->push_back(moveError);
                    }
                }
                if (updated)
                {
                    CopyToBuffer(m_RenameBuffer, sizeof(m_RenameBuffer),
                        updated->RelativePath.filename().generic_string());
                    CopyToBuffer(m_MoveBuffer, sizeof(m_MoveBuffer),
                        updated->RelativePath.generic_string());
                    if (context.ConsoleMessages)
                    {
                        context.ConsoleMessages->push_back("Moved asset " +
                            oldRelative.generic_string() + " to " +
                            updated->RelativePath.generic_string() + ".");
                    }
                }
                LogWarnings(registry, context.ConsoleMessages);
            }
        }

        ImGui::End();
    }
}
