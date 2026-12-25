#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace Mofai::Editor
{
    // Owns one asynchronously running game executable. Starting and polling never block the
    // editor; Stop terminates the process and waits briefly for it to exit.
    class GameProcess
    {
    public:
        GameProcess() = default;
        ~GameProcess();

        GameProcess(const GameProcess&) = delete;
        GameProcess& operator=(const GameProcess&) = delete;

        [[nodiscard]] bool Start(
            const std::filesystem::path& executable,
            const std::vector<std::string>& arguments,
            const std::filesystem::path& workingDirectory,
            std::string* error = nullptr);
        // Reaps a finished process and returns true while the child is still running.
        [[nodiscard]] bool IsRunning();
        // Terminates the child if running and records its final exit code when available.
        void Stop() noexcept;
        // Forgets a finished process and its exit code. Running processes are stopped first.
        void Reset() noexcept;

        [[nodiscard]] bool HasProcess() const noexcept { return m_Running; }
        [[nodiscard]] bool HasExitCode() const noexcept { return m_HasExitCode; }
        [[nodiscard]] int GetExitCode() const noexcept { return m_ExitCode; }

    private:
        bool Poll() noexcept;

#ifdef _WIN32
        void* m_ProcessHandle = nullptr;
#else
        int m_ProcessId = -1;
#endif
        bool m_Running = false;
        bool m_HasExitCode = false;
        int m_ExitCode = 0;
    };
}
