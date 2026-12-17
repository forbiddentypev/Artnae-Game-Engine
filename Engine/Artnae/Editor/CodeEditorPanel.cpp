#include "CodeEditorPanel.h"

#include <imgui.h>
#include <imgui_internal.h>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <sstream>

namespace Artnae::Editor
{
    namespace
    {
        std::string ReadText(const std::filesystem::path& path, std::string* error)
        {
            std::ifstream stream(path, std::ios::binary);
            if (!stream)
            {
                if (error)
                    *error = "Could not open source file: " + path.string();
                return {};
            }
            return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
        }

        bool WriteText(const std::filesystem::path& path, const std::string& text, std::string* error)
        {
            std::ofstream stream(path, std::ios::binary | std::ios::trunc);
            if (!stream)
            {
                if (error)
                    *error = "Could not save source file: " + path.string();
                return false;
            }
            stream.write(text.data(), static_cast<std::streamsize>(text.size()));
            if (!stream)
            {
                if (error)
                    *error = "Could not finish saving source file: " + path.string();
                return false;
            }
            return true;
        }

        bool IsSourceExtension(const std::filesystem::path& path)
        {
            const std::string extension = path.extension().string();
            return extension == ".cpp" || extension == ".cxx" || extension == ".cc" || extension == ".h" || extension == ".hpp" || extension == ".hh";
        }
    }

    CodeEditorPanel::CodeEditorPanel() : EditorPanel("C++ Editor") {}

    bool CodeEditorPanel::OpenSource(std::filesystem::path path, std::string* error)
    {
        if (path.empty())
            return false;
        path = std::filesystem::absolute(path).lexically_normal();
        if (!IsSourceExtension(path))
        {
            if (error)
                *error = "Only C/C++ source files can be opened in the code editor.";
            return false;
        }

        const std::string key = path.string();
        if (m_Documents.contains(key))
        {
            m_ActivePath = key;
            SetOpen(true);
            return true;
        }

        std::string text = ReadText(path, error);
        if (!error || error->empty())
        {
            SourceDocument document{path, text, {}, text, false, {}};
            document.EditBuffer.assign(document.Text.begin(), document.Text.end());
            document.EditBuffer.resize(std::max<std::size_t>(document.EditBuffer.size() + 4097, 8192));
            m_Documents.emplace(key, std::move(document));
            m_ActivePath = key;
            SetOpen(true);
            return true;
        }
        return false;
    }

    SourceDocument* CodeEditorPanel::GetDocument(const std::filesystem::path& path) noexcept
    {
        const std::string key = std::filesystem::absolute(path).lexically_normal().string();
        auto it = m_Documents.find(key);
        return it == m_Documents.end() ? nullptr : &it->second;
    }

    bool CodeEditorPanel::SaveActive(std::string* error)
    {
        auto it = m_Documents.find(m_ActivePath);
        if (it == m_Documents.end())
            return false;
        it->second.Text.assign(it->second.EditBuffer.data());
        if (!WriteText(it->second.Path, it->second.Text, error))
            return false;
        it->second.DiskText = it->second.Text;
        it->second.Unsaved = false;
        it->second.Warning.clear();
        return true;
    }

    bool CodeEditorPanel::CloseActive(std::string* error)
    {
        auto it = m_Documents.find(m_ActivePath);
        if (it == m_Documents.end())
            return false;
        if (it->second.Unsaved)
        {
            it->second.Warning = "Unsaved changes will be lost. Save or confirm close.";
            if (error)
                *error = it->second.Warning;
            return false;
        }
        m_Documents.erase(it);
        m_ActivePath.clear();
        if (!m_Documents.empty())
            m_ActivePath = m_Documents.begin()->first;
        return true;
    }

    void CodeEditorPanel::Render(PanelContext& context)
    {
        if (!IsOpen())
            return;
        if (!ImGui::Begin(GetName(), &m_Open))
        {
            ImGui::End();
            return;
        }
        SetOpen(m_Open);

        if (m_Documents.empty())
        {
            ImGui::TextDisabled("Open a .cpp or .h file from the Asset Browser.");
            ImGui::End();
            return;
        }

        if (ImGui::BeginTabBar("##SourceDocuments"))
        {
            std::vector<std::string> staleDocuments;
            for (auto& [key, document] : m_Documents)
            {
                std::string label = document.Path.filename().string();
                if (document.Unsaved)
                    label += "*";
                label += "##" + key;
                const bool selected = key == m_ActivePath;
                if (ImGui::BeginTabItem(label.c_str()))
                {
                    m_ActivePath = key;
                    ImGui::TextUnformatted(document.Path.string().c_str());
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Save"))
                    {
                        std::string error;
                        if (!SaveActive(&error) && context.ConsoleMessages)
                            context.ConsoleMessages->push_back(error);
                        else if (context.ConsoleMessages)
                            context.ConsoleMessages->push_back("Saved " + document.Path.string());
                    }
                    ImGui::SameLine();
                    if (ImGui::SmallButton("Close"))
                    {
                        if (document.Unsaved)
                            document.Warning = "Unsaved changes: save before closing or discard them below.";
                        else
                            staleDocuments.push_back(key);
                    }

                    if (!document.Warning.empty())
                    {
                        ImGui::TextColored(ImVec4(1.0f, 0.55f, 0.25f, 1.0f), "%s", document.Warning.c_str());
                        if (ImGui::SmallButton("Discard unsaved changes"))
                        {
                            document.Text = document.DiskText;
                            document.EditBuffer.assign(document.Text.begin(), document.Text.end());
                            document.EditBuffer.resize(std::max<std::size_t>(document.EditBuffer.size() + 4096, 8192));
                            document.Unsaved = false;
                            document.Warning.clear();
                        }
                    }

                    char* buffer = document.EditBuffer.data();
                    ImGuiInputTextFlags flags = ImGuiInputTextFlags_AllowTabInput | ImGuiInputTextFlags_CallbackEdit;
                    ImVec2 size = ImGui::GetContentRegionAvail();
                    size.y = std::max(size.y, 160.0f);
                    ImGui::InputTextMultiline("##SourceText", buffer, document.EditBuffer.size(), size, flags);
                    document.Text.assign(buffer);
                    document.Unsaved = document.Text != document.DiskText;
                    ImGui::EndTabItem();
                }
            }
            ImGui::EndTabBar();
            for (const std::string& key : staleDocuments)
            {
                m_Documents.erase(key);
                if (m_ActivePath == key)
                    m_ActivePath = m_Documents.empty() ? std::string{} : m_Documents.begin()->first;
            }
        }
        ImGui::End();
    }
}
