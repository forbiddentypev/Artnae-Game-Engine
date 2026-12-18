#include "AssetHash.h"

#include <array>
#include <fstream>

namespace Artnae
{
    namespace
    {
        constexpr char HexDigits[] = "0123456789abcdef";

        int HexValue(char character) noexcept
        {
            if (character >= '0' && character <= '9')
                return character - '0';
            if (character >= 'a' && character <= 'f')
                return character - 'a' + 10;
            if (character >= 'A' && character <= 'F')
                return character - 'A' + 10;
            return -1;
        }
    }

    void ContentHasher::Update(std::span<const std::byte> data) noexcept
    {
        for (const std::byte value : data)
        {
            m_Hash ^= static_cast<std::uint8_t>(value);
            m_Hash *= Fnv1aPrime;
        }
    }

    void ContentHasher::Update(std::string_view data) noexcept
    {
        Update(std::as_bytes(std::span{data.data(), data.size()}));
    }

    std::uint64_t HashBytes(std::span<const std::byte> data) noexcept
    {
        ContentHasher hasher;
        hasher.Update(data);
        return hasher.Value();
    }

    bool HashFile(const std::filesystem::path& path, std::uint64_t& outHash, std::string* error)
    {
        std::ifstream stream(path, std::ios::binary);
        if (!stream)
        {
            if (error)
                *error = "Could not open file for hashing: " + path.string();
            return false;
        }

        ContentHasher hasher;
        std::array<char, 65536> buffer{};
        while (stream)
        {
            stream.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
            const auto bytesRead = stream.gcount();
            if (bytesRead > 0)
            {
                hasher.Update(std::as_bytes(
                    std::span{buffer.data(), static_cast<std::size_t>(bytesRead)}));
            }
        }
        if (!stream.eof())
        {
            if (error)
                *error = "Failed while reading file for hashing: " + path.string();
            return false;
        }

        outHash = hasher.Value();
        if (error)
            error->clear();
        return true;
    }

    std::string FormatContentHash(std::uint64_t hash)
    {
        std::string result(16, '0');
        for (std::size_t index = 0; index < 16; ++index)
        {
            const std::size_t shift = (15 - index) * 4;
            result[index] = HexDigits[(hash >> shift) & 0x0fu];
        }
        return result;
    }

    std::optional<std::uint64_t> ParseContentHash(std::string_view text) noexcept
    {
        if (text.size() != 16)
            return std::nullopt;
        std::uint64_t value = 0;
        for (const char character : text)
        {
            const int digit = HexValue(character);
            if (digit < 0)
                return std::nullopt;
            value = (value << 4) | static_cast<std::uint64_t>(digit);
        }
        return value;
    }
}
