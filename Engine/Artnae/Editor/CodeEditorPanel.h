#pragma once

#include "EditorPanel.h"

#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace Artnae::Editor
{
    struct SourceDocument
    {
        std::filesystem::path Path;
        std::string Text;
        std::vector<char> EditBuffer;
        std::string DiskText;
        bool Unsaved = false;
        std::string Warning;
        std::vector<char> EditorBuffer;
    };

    class CodeEditorPanel final : public EditorPanel
    {
    public:
        CodeEditorPanel();

        [[nodiscard]] bool OpenSource(std::filesystem::path path, std::string* error = nullptr);
        [[nodiscard]] SourceDocument* GetDocument(const std::filesystem::path& path) noexcept;
        [[nodiscard]] bool SaveActive(std::string* error = nullptr);
        [[nodiscard]] bool CloseActive(std::string* error = nullptr);
        [[nodiscard]] std::size_t GetOpenDocumentCount() const noexcept { return m_Documents.size(); }

        void Render(PanelContext& context) override;

    private:
        std::map<std::string, SourceDocument> m_Documents;
        std::string m_ActivePath;
        bool m_Open = true;
    };
}
