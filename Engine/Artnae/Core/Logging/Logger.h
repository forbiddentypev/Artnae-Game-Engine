
#pragma once

#include <format>
#include <string>

namespace Artnae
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

#define ARTNAE_CORE_TRACE(...) ::Artnae::Logger::CoreTrace(std::format(__VA_ARGS__))
#define ARTNAE_CORE_INFO(...) ::Artnae::Logger::CoreInfo(std::format(__VA_ARGS__))
#define ARTNAE_CORE_WARN(...) ::Artnae::Logger::CoreWarn(std::format(__VA_ARGS__))
#define ARTNAE_CORE_ERROR(...) ::Artnae::Logger::CoreError(std::format(__VA_ARGS__))
#define ARTNAE_CORE_CRITICAL(...) ::Artnae::Logger::CoreCritical(std::format(__VA_ARGS__))

#define ARTNAE_TRACE(...) ::Artnae::Logger::Trace(std::format(__VA_ARGS__))
#define ARTNAE_INFO(...) ::Artnae::Logger::Info(std::format(__VA_ARGS__))
#define ARTNAE_WARN(...) ::Artnae::Logger::Warn(std::format(__VA_ARGS__))
#define ARTNAE_ERROR(...) ::Artnae::Logger::Error(std::format(__VA_ARGS__))
#define ARTNAE_CRITICAL(...) ::Artnae::Logger::Critical(std::format(__VA_ARGS__))

