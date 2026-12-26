#pragma once

#include <Core/EngineVersionConfig.h>

#include <charconv>
#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace Mofai
{
    struct SemanticVersion
    {
        std::uint32_t Major = 0;
        std::uint32_t Minor = 0;
        std::uint32_t Patch = 0;
        std::string Suffix;

        [[nodiscard]] bool operator==(const SemanticVersion&) const = default;

        [[nodiscard]] std::strong_ordering operator<=>(const SemanticVersion& other) const noexcept
        {
            if (auto cmp = Major <=> other.Major; cmp != 0)
                return cmp;
            if (auto cmp = Minor <=> other.Minor; cmp != 0)
                return cmp;
            if (auto cmp = Patch <=> other.Patch; cmp != 0)
                return cmp;
            if (Suffix.empty() && other.Suffix.empty())
                return std::strong_ordering::equal;
            if (Suffix.empty())
                return std::strong_ordering::greater;
            if (other.Suffix.empty())
                return std::strong_ordering::less;
            if (Suffix < other.Suffix)
                return std::strong_ordering::less;
            if (Suffix > other.Suffix)
                return std::strong_ordering::greater;
            return std::strong_ordering::equal;
        }
    };

    inline constexpr std::uint32_t EngineVersionMajor = MOFAI_ENGINE_VERSION_MAJOR;
    inline constexpr std::uint32_t EngineVersionMinor = MOFAI_ENGINE_VERSION_MINOR;
    inline constexpr std::uint32_t EngineVersionPatch = MOFAI_ENGINE_VERSION_PATCH;

    [[nodiscard]] inline std::string_view GetEngineVersionString() noexcept
    {
        return MOFAI_ENGINE_VERSION_STRING;
    }

    [[nodiscard]] inline std::optional<SemanticVersion> ParseEngineVersion(std::string_view text)
    {
        if (text.empty())
            return std::nullopt;

        SemanticVersion result;
        std::size_t pos = 0;

        auto parseComponent = [&](std::uint32_t& out) -> bool {
            const std::size_t start = pos;
            while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9')
                ++pos;
            if (pos == start)
                return false;
            const std::string_view digits = text.substr(start, pos - start);
            std::uint32_t value = 0;
            const auto [ptr, ec] = std::from_chars(digits.data(), digits.data() + digits.size(), value);
            if (ec != std::errc{} || ptr != digits.data() + digits.size())
                return false;
            out = value;
            return true;
        };

        if (!parseComponent(result.Major))
            return std::nullopt;
        if (pos >= text.size() || text[pos] != '.')
            return std::nullopt;
        ++pos;
        if (!parseComponent(result.Minor))
            return std::nullopt;
        if (pos < text.size() && text[pos] == '.')
        {
            ++pos;
            if (!parseComponent(result.Patch))
                return std::nullopt;
        }
        if (pos < text.size())
        {
            if (text[pos] != '-' && text[pos] != '+')
                return std::nullopt;
            result.Suffix = std::string{text.substr(pos)};
        }
        return result;
    }

    enum class EngineVersionCompatibility
    {
        Match,
        Unspecified,
        DifferentPatch,
        DifferentMinor,
        DifferentMajor,
        NewerThanEngine,
        Invalid
    };

    struct EngineVersionCheck
    {
        EngineVersionCompatibility Status = EngineVersionCompatibility::Match;
        std::string RecordedVersion;
        std::string RunningVersion;
        std::string Message;

        [[nodiscard]] bool IsExactMatch() const noexcept
        {
            return Status == EngineVersionCompatibility::Match;
        }

        [[nodiscard]] bool RequiresConfirmation() const noexcept
        {
            return Status != EngineVersionCompatibility::Match &&
                Status != EngineVersionCompatibility::Unspecified;
        }
    };

    [[nodiscard]] inline EngineVersionCheck CheckEngineVersionCompatibility(
        std::string_view recordedVersion,
        std::string_view runningVersion = GetEngineVersionString())
    {
        EngineVersionCheck check;
        check.RecordedVersion = std::string{recordedVersion};
        check.RunningVersion = std::string{runningVersion};

        if (recordedVersion.empty())
        {
            check.Status = EngineVersionCompatibility::Unspecified;
            check.Message = "Project does not record a Mofai engine version. "
                "The running engine version (" + check.RunningVersion + ") will be used without modifying the project file.";
            return check;
        }

        if (recordedVersion == runningVersion)
        {
            check.Status = EngineVersionCompatibility::Match;
            return check;
        }

        const auto recorded = ParseEngineVersion(recordedVersion);
        const auto running = ParseEngineVersion(runningVersion);
        if (!recorded || !running)
        {
            check.Status = EngineVersionCompatibility::Invalid;
            check.Message = "Project records an unrecognized engine version '" + check.RecordedVersion +
                "' (running Mofai " + check.RunningVersion + "). Explicit confirmation is required to open it.";
            return check;
        }

        if (*recorded == *running)
        {
            check.Status = EngineVersionCompatibility::Match;
            return check;
        }

        if (*recorded > *running)
        {
            check.Status = EngineVersionCompatibility::NewerThanEngine;
            check.Message = "Project targets newer Mofai version " + check.RecordedVersion +
                " than the running version (" + check.RunningVersion + "). "
                "Opening it with an older engine is not recommended and requires explicit confirmation.";
            return check;
        }

        if (recorded->Major != running->Major)
        {
            check.Status = EngineVersionCompatibility::DifferentMajor;
            check.Message = "Project targets Mofai " + check.RecordedVersion +
                ", which differs in major version from the running engine (" + check.RunningVersion +
                "). Mofai will not migrate it automatically.";
            return check;
        }

        if (recorded->Minor != running->Minor)
        {
            check.Status = EngineVersionCompatibility::DifferentMinor;
            check.Message = "Project targets Mofai " + check.RecordedVersion +
                ", which differs in minor version from the running engine (" + check.RunningVersion +
                "). Mofai will not migrate it automatically.";
            return check;
        }

        check.Status = EngineVersionCompatibility::DifferentPatch;
        check.Message = "Project targets Mofai " + check.RecordedVersion +
            " while the running engine is " + check.RunningVersion +
            ". Mofai will keep the project's recorded version unless explicitly changed.";
        return check;
    }
}
