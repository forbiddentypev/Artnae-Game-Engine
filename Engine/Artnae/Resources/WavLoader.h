#pragma once

#include "ResourceTypes.h"

#include <cstdint>
#include <filesystem>
#include <span>
#include <string>

namespace Artnae
{
    // Decodes a RIFF/WAVE file into normalized 16-bit PCM. Supports mono/stereo 8/16/24/32-bit PCM
    // and 32-bit IEEE float.
    [[nodiscard]] bool DecodeWav(
        std::span<const std::uint8_t> bytes,
        AudioData& outAudio,
        std::string* error = nullptr);

    [[nodiscard]] bool LoadWavFile(
        const std::filesystem::path& path,
        AudioData& outAudio,
        std::string* error = nullptr);
}
