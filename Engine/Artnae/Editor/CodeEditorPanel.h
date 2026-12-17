#pragma once

#include "EditorPanel.h"

#include <cstddef>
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
        bool CloseConfirmPending = false;
        bool FocusRequested = false;
        bool NeedsInitialDock = true;
        int CursorLine = 1;
        int CursorColumn = 1;
        int CursorByteOffset = 0;
        int PendingGotoLine = 0;
        int PendingGotoColumn = 1;
        int GoToLineInput = 1;
    };

    class CodeEditorPanel final : public EditorPanel
    {
    public:
        CodeEditorPanel();

        [[nodiscard]] bool OpenSource(std::filesystem::path path, std::string* error = nullptr);
        [[nodiscard]] bool OpenAtLocation(
            std::filesystem::path path,
            int line,
            int column = 1,
            std::string* error = nullptr);
        [[nodiscard]] SourceDocument* GetDocument(const std::filesystem::path& path) noexcept;
        [[nodiscard]] const SourceDocument* GetDocument(const std::filesystem::path& path) const noexcept;
        [[nodiscard]] const std::filesystem::path& GetActivePath() const noexcept { return m_ActiveDocumentPath; }
        [[nodiscard]] bool SaveDocument(const std::filesystem::path& path, std::string* error = nullptr);
        [[nodiscard]] bool SaveActive(std::string* error = nullptr);
        [[nodiscard]] bool CloseDocument(
            const std::filesystem::path& path,
            bool forceDiscard = false,
            std::string* error = nullptr);
        [[nodiscard]] bool CloseActive(std::string* error = nullptr);
        [[nodiscard]] std::size_t GetOpenDocumentCount() const noexcept { return m_Documents.size(); }

        void SetDefaultDockId(unsigned int dockId) noexcept { m_DefaultDockId = dockId; }
        void Render(PanelContext& context) override;

    private:
        void RenderDocumentWindow(
            const std::string& key,
            SourceDocument& document,
            PanelContext& context,
            std::vector<std::string>& closedKeys);

        std::map<std::string, SourceDocument> m_Documents;
        std::string m_ActiveKey;
        std::filesystem::path m_ActiveDocumentPath;
        unsigned int m_DefaultDockId = 0;
    };
}
