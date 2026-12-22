
#pragma once

#include <format>
#include <string>

namespace Mofai
{
    class Logger
    {
    public:
        static void Init();
        static void Shutdown();
        static bool IsInitialized();

        static void CoreTrace(const std::string& message);
        static void CoreInfo(const std::string& message);
        static void CoreWarn(const std::string& message);
        static void CoreError(const std::string& message);
        static void CoreCritical(const std::string& message);

        static void Trace(const std::string& message);
        static void Info(const std::string& message);
        static void Warn(const std::string& message);
        static void Error(const std::string& message);
        static void Critical(const std::string& message);
    };
}

#define MF_CORE_TRACE(...) ::Mofai::Logger::CoreTrace(std::format(__VA_ARGS__))
#define MF_CORE_INFO(...) ::Mofai::Logger::CoreInfo(std::format(__VA_ARGS__))
#define MF_CORE_WARN(...) ::Mofai::Logger::CoreWarn(std::format(__VA_ARGS__))
#define MF_CORE_ERROR(...) ::Mofai::Logger::CoreError(std::format(__VA_ARGS__))
#define MF_CORE_CRITICAL(...) ::Mofai::Logger::CoreCritical(std::format(__VA_ARGS__))

#define MF_TRACE(...) ::Mofai::Logger::Trace(std::format(__VA_ARGS__))
#define MF_INFO(...) ::Mofai::Logger::Info(std::format(__VA_ARGS__))
#define MF_WARN(...) ::Mofai::Logger::Warn(std::format(__VA_ARGS__))
#define MF_ERROR(...) ::Mofai::Logger::Error(std::format(__VA_ARGS__))
#define MF_CRITICAL(...) ::Mofai::Logger::Critical(std::format(__VA_ARGS__))

