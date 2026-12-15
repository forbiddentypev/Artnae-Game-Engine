
#include "Logger.h"

#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>

namespace Artnae
{
    namespace
    {
        std::shared_ptr<spdlog::logger> s_CoreLogger;
        std::shared_ptr<spdlog::logger> s_ClientLogger;
    }

    void Logger::Init()
    {
        if (s_CoreLogger && s_ClientLogger)
            return;

        s_CoreLogger = spdlog::stdout_color_mt("ARTNAE");
        s_ClientLogger = spdlog::stdout_color_mt("APP");

        s_CoreLogger->set_pattern("[%T] [%^%l%$] [CORE] %v");
        s_ClientLogger->set_pattern("[%T] [%^%l%$] [APP] %v");

        s_CoreLogger->set_level(spdlog::level::trace);
        s_ClientLogger->set_level(spdlog::level::trace);
    }

    void Logger::Shutdown()
    {
        s_CoreLogger.reset();
        s_ClientLogger.reset();
        spdlog::shutdown();
    }

    bool Logger::IsInitialized()
    {
        return static_cast<bool>(s_CoreLogger) &&
            static_cast<bool>(s_ClientLogger);
    }

    #define ARTNAE_LOG_IMPL(Name, LoggerInstance, Level) \
        void Logger::Name(const std::string& message) \
        { \
            if (LoggerInstance) \
                LoggerInstance->Level(message); \
        }

    ARTNAE_LOG_IMPL(CoreTrace, s_CoreLogger, trace)
    ARTNAE_LOG_IMPL(CoreInfo, s_CoreLogger, info)
    ARTNAE_LOG_IMPL(CoreWarn, s_CoreLogger, warn)
    ARTNAE_LOG_IMPL(CoreError, s_CoreLogger, error)
    ARTNAE_LOG_IMPL(CoreCritical, s_CoreLogger, critical)

    ARTNAE_LOG_IMPL(Trace, s_ClientLogger, trace)
    ARTNAE_LOG_IMPL(Info, s_ClientLogger, info)
    ARTNAE_LOG_IMPL(Warn, s_ClientLogger, warn)
    ARTNAE_LOG_IMPL(Error, s_ClientLogger, error)
    ARTNAE_LOG_IMPL(Critical, s_ClientLogger, critical)

    #undef ARTNAE_LOG_IMPL
}

