#include "WavLoader.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <vector>

namespace Artnae
{
    namespace
    {
        std::uint16_t ReadU16(const std::uint8_t* data) noexcept
        {
            return static_cast<std::uint16_t>(data[0] | (static_cast<std::uint16_t>(data[1]) << 8));
        }

        std::uint32_t ReadU32(const std::uint8_t* data) noexcept
        {
            return static_cast<std::uint32_t>(data[0]) |
                (static_cast<std::uint32_t>(data[1]) << 8) |
                (static_cast<std::uint32_t>(data[2]) << 16) |
                (static_cast<std::uint32_t>(data[3]) << 24);
        }

        bool MatchesTag(const std::uint8_t* data, const char* tag) noexcept
        {
            return std::memcmp(data, tag, 4) == 0;
        }

        float ClampSample(float value) noexcept
        {
            return std::clamp(value, -1.0f, 1.0f);
        }

        std::int16_t ToPcm16(float normalized) noexcept
        {
            const long scaled = std::lround(ClampSample(normalized) * 32767.0f);
            return static_cast<std::int16_t>(std::clamp<long>(scaled, -32768, 32767));
        }

        void SetError(std::string* error, const std::string& message)
        {
            if (error)
                *error = message;
        }
    }

    bool DecodeWav(std::span<const std::uint8_t> bytes, AudioData& outAudio, std::string* error)
    {
        outAudio = {};
        if (bytes.size() < 12 || !MatchesTag(bytes.data(), "RIFF") || !MatchesTag(bytes.data() + 8, "WAVE"))
        {
            SetError(error, "File is not a RIFF/WAVE audio file.");
            return false;
        }

        bool hasFormat = false;
        std::uint16_t format = 0;
        std::uint16_t channels = 0;
        std::uint32_t sampleRate = 0;
        std::uint16_t bitsPerSample = 0;
        std::uint32_t blockAlign = 0;
        std::span<const std::uint8_t> dataChunk;
        bool hasData = false;

        std::size_t offset = 12;
        while (offset + 8 <= bytes.size())
        {
            const std::uint8_t* header = bytes.data() + offset;
            const std::uint32_t chunkSize = ReadU32(header + 4);
            offset += 8;
            const std::size_t available = bytes.size() - offset;
            if (chunkSize > available)
            {
                SetError(error, "WAV chunk extends past the end of the file.");
                return false;
            }

            if (MatchesTag(header, "fmt "))
            {
                if (chunkSize < 16)
                {
                    SetError(error, "WAV fmt chunk is truncated.");
                    return false;
                }
                const std::uint8_t* fmt = bytes.data() + offset;
                format = ReadU16(fmt);
                channels = ReadU16(fmt + 2);
                sampleRate = ReadU32(fmt + 4);
                blockAlign = ReadU16(fmt + 12);
                bitsPerSample = ReadU16(fmt + 14);
                if (format == 0xFFFE)
                {
                    if (chunkSize < 40)
                    {
                        SetError(error, "WAVE_FORMAT_EXTENSIBLE fmt chunk is truncated.");
                        return false;
                    }
                    format = ReadU16(fmt + 24);
                }
                hasFormat = true;
            }
            else if (MatchesTag(header, "data"))
            {
                dataChunk = bytes.subspan(offset, chunkSize);
                hasData = true;
            }

            offset += chunkSize + (chunkSize & 1u);
        }

        if (!hasFormat || !hasData)
        {
            SetError(error, "WAV file is missing a fmt or data chunk.");
            return false;
        }
        if (format != 1 && format != 3)
        {
            SetError(error, "Unsupported WAV audio format (only PCM and IEEE float are supported).");
            return false;
        }
        if (channels != 1 && channels != 2)
        {
            SetError(error, "Only mono and stereo WAV audio is supported.");
            return false;
        }
        if (sampleRate == 0 || sampleRate > 384000)
        {
            SetError(error, "WAV sample rate is invalid or unsupported.");
            return false;
        }
        if (format == 3 && bitsPerSample != 32)
        {
            SetError(error, "Only 32-bit IEEE float WAV audio is supported.");
            return false;
        }
        if (format == 1 && bitsPerSample != 8 && bitsPerSample != 16 && bitsPerSample != 24 && bitsPerSample != 32)
        {
            SetError(error, "Unsupported PCM bit depth in WAV file.");
            return false;
        }

        const std::size_t bytesPerSample = bitsPerSample / 8u;
        const std::size_t frameSize = bytesPerSample * channels;
        if (blockAlign != 0 && blockAlign != frameSize)
        {
            SetError(error, "WAV block alignment does not match its channel layout.");
            return false;
        }
        if (dataChunk.size() < frameSize)
        {
            SetError(error, "WAV data chunk is too small to contain samples.");
            return false;
        }
        const std::size_t frameCount = dataChunk.size() / frameSize;

        std::vector<std::int16_t> samples;
        samples.reserve(frameCount * channels);
        const std::uint8_t* cursor = dataChunk.data();
        for (std::size_t frame = 0; frame < frameCount; ++frame)
        {
            for (std::uint16_t channel = 0; channel < channels; ++channel)
            {
                float normalized = 0.0f;
                if (format == 3)
                {
                    std::uint32_t raw = 0;
                    std::memcpy(&raw, cursor, sizeof(raw));
                    float value = 0.0f;
                    std::memcpy(&value, &raw, sizeof(value));
                    normalized = ClampSample(value);
                }
                else if (bitsPerSample == 8)
                {
                    normalized = (static_cast<int>(cursor[0]) - 128) / 128.0f;
                }
                else if (bitsPerSample == 16)
                {
                    const auto value = static_cast<std::int16_t>(ReadU16(cursor));
                    normalized = static_cast<float>(value) / 32768.0f;
                }
                else if (bitsPerSample == 24)
                {
                    std::int32_t value = static_cast<std::int32_t>(cursor[0]) |
                        (static_cast<std::int32_t>(cursor[1]) << 8) |
                        (static_cast<std::int32_t>(cursor[2]) << 16);
                    if (value & 0x800000)
                        value |= ~0xFFFFFF;
                    normalized = static_cast<float>(value) / 8388608.0f;
                }
                else
                {
                    std::int32_t value = 0;
                    std::memcpy(&value, cursor, sizeof(value));
                    normalized = static_cast<float>(static_cast<double>(value) / 2147483648.0);
                }
                samples.push_back(ToPcm16(normalized));
                cursor += bytesPerSample;
            }
        }

        outAudio.SampleRate = static_cast<int>(sampleRate);
        outAudio.Channels = static_cast<int>(channels);
        outAudio.Samples = std::move(samples);
        if (error)
            error->clear();
        return true;
    }

    bool LoadWavFile(const std::filesystem::path& path, AudioData& outAudio, std::string* error)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file)
        {
            SetError(error, "Could not open WAV file: " + path.string());
            return false;
        }
        std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        if (!file.good() && !file.eof())
        {
            SetError(error, "Could not read WAV file: " + path.string());
            return false;
        }
        return DecodeWav(bytes, outAudio, error);
    }
}
