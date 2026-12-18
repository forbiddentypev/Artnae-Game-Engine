#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace Artnae
{
    // Small, stable 64-bit FNV-1a hash for asset move detection. It is not a cryptographic hash.
    inline constexpr std::uint64_t Fnv1aOffsetBasis = 14695981039346656037ull;
    inline constexpr std::uint64_t Fnv1aPrime = 1099511628211ull;

    class ContentHasher
    {
    public:
        void Update(std::span<const std::byte> data) noexcept;
        void Update(std::string_view data) noexcept;
        [[nodiscard]] std::uint64_t Value() const noexcept { return m_Hash; }

    private:
        std::uint64_t m_Hash = Fnv1aOffsetBasis;
    };

    [[nodiscard]] std::uint64_t HashBytes(std::span<const std::byte> data) noexcept;
    [[nodiscard]] bool HashFile(
        const std::filesystem::path& path,
        std::uint64_t& outHash,
        std::string* error = nullptr);

    [[nodiscard]] std::string FormatContentHash(std::uint64_t hash);
    [[nodiscard]] std::optional<std::uint64_t> ParseContentHash(std::string_view text) noexcept;
}
