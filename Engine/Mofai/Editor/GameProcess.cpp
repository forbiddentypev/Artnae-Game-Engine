#include "GameProcess.h"

#include <chrono>
#include <thread>

#if defined(_WIN32)
    #define WIN32_LEAN_AND_MEAN
    #include <windows.h>
#else
    #include <cerrno>
    #include <csignal>
    #include <cstring>
    #include <sys/types.h>
    #include <sys/wait.h>
    #include <unistd.h>
#endif

namespace Mofai::Editor
{
    GameProcess::~GameProcess()
    {
        Stop();
    }

    bool GameProcess::Start(
        const std::filesystem::path& executable,
        const std::vector<std::string>& arguments,
        const std::filesystem::path& workingDirectory,
        std::string* error)
    {
        if (error)
            error->clear();
        if (m_Running)
            Stop();
        Reset();
        if (executable.empty())
        {
            if (error)
                *error = "No game executable path was provided.";
            return false;
        }
        std::error_code filesystemError;
        if (!std::filesystem::is_regular_file(executable, filesystemError) || filesystemError)
        {
            if (error)
                *error = "Game executable does not exist: " + executable.string();
            return false;
        }

#if defined(_WIN32)
        std::wstring commandLine = L"\"" + executable.wstring() + L"\"";
        for (const std::string& argument : arguments)
        {
            const std::filesystem::path argumentPath{argument};
            commandLine += L" \"" + argumentPath.wstring() + L"\"";
        }
        std::wstring workingDirectoryText = workingDirectory.wstring();
        STARTUPINFOW startupInfo{};
        startupInfo.cb = sizeof(startupInfo);
        PROCESS_INFORMATION processInfo{};
        std::vector<wchar_t> mutableCommandLine(commandLine.begin(), commandLine.end());
        mutableCommandLine.push_back(L'\0');
        const BOOL created = CreateProcessW(
            executable.wstring().c_str(),
            mutableCommandLine.data(),
            nullptr,
            nullptr,
            FALSE,
            CREATE_NEW_PROCESS_GROUP,
            nullptr,
            workingDirectoryText.empty() ? nullptr : workingDirectoryText.c_str(),
            &startupInfo,
            &processInfo);
        if (!created)
        {
            if (error)
                *error = "Could not launch game executable '" + executable.string() + "' (Windows error " +
                    std::to_string(GetLastError()) + ").";
            return false;
        }
        CloseHandle(processInfo.hThread);
        m_ProcessHandle = processInfo.hProcess;
        m_Running = true;
        return true;
#else
        const std::filesystem::path absoluteExecutable = executable.is_absolute()
            ? executable
            : std::filesystem::absolute(executable, filesystemError);
        if (filesystemError || absoluteExecutable.empty())
        {
            if (error)
                *error = "Could not resolve game executable path: " + executable.string();
            return false;
        }
        if (access(absoluteExecutable.c_str(), X_OK) != 0)
        {
            if (error)
                *error = "Game executable is not executable: " + executable.string() +
                    " (" + std::strerror(errno) + ").";
            return false;
        }
        std::vector<std::string> storage;
        storage.reserve(arguments.size() + 1);
        storage.push_back(executable.string());
        for (const std::string& argument : arguments)
            storage.push_back(argument);
        std::vector<char*> argv;
        argv.reserve(storage.size() + 1);
        for (std::string& argument : storage)
            argv.push_back(argument.data());
        argv.push_back(nullptr);

        const pid_t pid = fork();
        if (pid < 0)
        {
            if (error)
                *error = "Could not fork to launch game executable: " + std::string{std::strerror(errno)};
            return false;
        }
        if (pid == 0)
        {
            if (!workingDirectory.empty())
            {
                if (chdir(workingDirectory.c_str()) != 0)
                    _exit(127);
            }
            execv(absoluteExecutable.c_str(), argv.data());
            _exit(127);
        }
        m_ProcessId = static_cast<int>(pid);
        m_Running = true;
        return true;
#endif
    }

    bool GameProcess::Poll() noexcept
    {
        if (!m_Running)
            return false;
#if defined(_WIN32)
        if (!m_ProcessHandle)
        {
            m_Running = false;
            return false;
        }
        const DWORD waitResult = WaitForSingleObject(m_ProcessHandle, 0);
        if (waitResult == WAIT_TIMEOUT)
            return true;
        DWORD exitCode = 0;
        if (waitResult == WAIT_OBJECT_0)
            GetExitCodeProcess(m_ProcessHandle, &exitCode);
        CloseHandle(m_ProcessHandle);
        m_ProcessHandle = nullptr;
        m_Running = false;
        m_HasExitCode = true;
        m_ExitCode = static_cast<int>(exitCode);
        return false;
#else
        if (m_ProcessId <= 0)
            return false;
        int status = 0;
        const pid_t result = waitpid(static_cast<pid_t>(m_ProcessId), &status, WNOHANG);
        if (result == 0)
            return true;
        m_Running = false;
        m_ProcessId = -1;
        if (result > 0)
        {
            m_HasExitCode = true;
            if (WIFEXITED(status))
                m_ExitCode = WEXITSTATUS(status);
            else if (WIFSIGNALED(status))
                m_ExitCode = 128 + WTERMSIG(status);
            else
                m_ExitCode = -1;
        }
        return false;
#endif
    }

    bool GameProcess::IsRunning()
    {
        return Poll();
    }

    void GameProcess::Stop() noexcept
    {
        if (!m_Running)
            return;
#if defined(_WIN32)
        if (m_ProcessHandle)
        {
            TerminateProcess(static_cast<HANDLE>(m_ProcessHandle), 1);
            WaitForSingleObject(static_cast<HANDLE>(m_ProcessHandle), 500);
        }
        Poll();
#else
        if (m_ProcessId > 0)
        {
            kill(static_cast<pid_t>(m_ProcessId), SIGTERM);
            for (int attempt = 0; attempt < 50; ++attempt)
            {
                if (!Poll())
                    return;
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
            if (m_ProcessId > 0)
                kill(static_cast<pid_t>(m_ProcessId), SIGKILL);
            for (int attempt = 0; attempt < 50; ++attempt)
            {
                if (!Poll())
                    return;
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
            }
        }
        m_Running = false;
        m_ProcessId = -1;
#endif
    }

    void GameProcess::Reset() noexcept
    {
        if (m_Running)
            Stop();
        m_Running = false;
        m_HasExitCode = false;
        m_ExitCode = 0;
#if defined(_WIN32)
        if (m_ProcessHandle)
        {
            CloseHandle(static_cast<HANDLE>(m_ProcessHandle));
            m_ProcessHandle = nullptr;
        }
#else
        m_ProcessId = -1;
#endif
    }
}
