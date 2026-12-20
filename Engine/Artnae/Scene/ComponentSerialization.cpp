#include "ComponentSerialization.h"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <map>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <system_error>

namespace Artnae
{
    namespace
    {
        constexpr char HexDigits[] = "0123456789ABCDEF";

        bool IsUnreserved(char character) noexcept
        {
            const auto value = static_cast<unsigned char>(character);
            return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') ||
                (value >= '0' && value <= '9') || character == '-' || character == '_' ||
                character == '.' || character == '~';
        }

        std::string Encode(std::string_view text)
        {
            std::string encoded;
            encoded.reserve(text.size());
            for (const char character : text)
            {
                if (IsUnreserved(character))
                {
                    encoded.push_back(character);
                    continue;
                }
                const auto value = static_cast<unsigned char>(character);
                encoded.push_back('%');
                encoded.push_back(HexDigits[(value >> 4) & 0xF]);
                encoded.push_back(HexDigits[value & 0xF]);
            }
            return encoded;
        }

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

        bool Decode(std::string_view encoded, std::string& out, std::string& error)
        {
            out.clear();
            out.reserve(encoded.size());
            for (std::size_t index = 0; index < encoded.size(); ++index)
            {
                const char character = encoded[index];
                if (character != '%')
                {
                    out.push_back(character);
                    continue;
                }
                if (index + 2 >= encoded.size())
                {
                    error = "Malformed percent escape in component value.";
                    return false;
                }
                const int high = HexValue(encoded[index + 1]);
                const int low = HexValue(encoded[index + 2]);
                if (high < 0 || low < 0)
                {
                    error = "Malformed percent escape in component value.";
                    return false;
                }
                out.push_back(static_cast<char>((high << 4) | low));
                index += 2;
            }
            return true;
        }

        bool ParseFloatToken(std::string_view token, float& out)
        {
            double value = 0.0;
            const auto result = std::from_chars(token.data(), token.data() + token.size(), value);
            if (result.ec != std::errc{} || result.ptr != token.data() + token.size() || !std::isfinite(value))
                return false;
            out = static_cast<float>(value);
            return true;
        }

        std::string FormatFloat(float value)
        {
            char buffer[64];
            const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value,
                std::chars_format::general, std::numeric_limits<float>::max_digits10);
            if (result.ec != std::errc{})
                return "0";
            return std::string(buffer, result.ptr);
        }

        std::map<std::string, ComponentSerializer, std::less<>>& Serializers()
        {
            static std::map<std::string, ComponentSerializer, std::less<>> serializers;
            return serializers;
        }

        std::mutex& SerializerMutex()
        {
            static std::mutex mutex;
            return mutex;
        }
    }

    void ComponentWriter::Add(std::string_view key, std::string value)
    {
        if (!m_Payload.empty())
            m_Payload.push_back(' ');
        m_Payload.append(key);
        m_Payload.push_back('=');
        m_Payload.append(Encode(value));
    }

    void ComponentWriter::Float(std::string_view key, float value)
    {
        Add(key, FormatFloat(value));
    }

    void ComponentWriter::String(std::string_view key, std::string_view value)
    {
        Add(key, std::string(value));
    }

    void ComponentWriter::AssetId(std::string_view key, const Artnae::AssetId& value)
    {
        Add(key, value.IsValid() ? value.ToString() : std::string("-"));
    }

    void ComponentWriter::Vector3(std::string_view key, const Math::Vector3& value)
    {
        Add(key, FormatFloat(value.x) + "," + FormatFloat(value.y) + "," + FormatFloat(value.z));
    }

    void ComponentWriter::Quaternion(std::string_view key, const Math::Quaternion& value)
    {
        Add(key, FormatFloat(value.w) + "," + FormatFloat(value.x) + "," +
            FormatFloat(value.y) + "," + FormatFloat(value.z));
    }

    bool ComponentReader::Parse(std::string_view payload, std::string& error)
    {
        m_Entries.clear();
        m_Used.clear();
        m_Error.clear();

        std::size_t position = 0;
        while (position < payload.size())
        {
            while (position < payload.size() && payload[position] == ' ')
                ++position;
            if (position >= payload.size())
                break;

            const std::size_t tokenStart = position;
            while (position < payload.size() && payload[position] != ' ')
                ++position;
            const std::string_view token = payload.substr(tokenStart, position - tokenStart);
            const std::size_t separator = token.find('=');
            if (separator == std::string_view::npos || separator == 0)
            {
                error = "Component payload contains a malformed token.";
                return false;
            }

            const std::string key(token.substr(0, separator));
            std::string value;
            if (!Decode(token.substr(separator + 1), value, error))
                return false;
            if (!m_Entries.emplace(key, std::move(value)).second)
            {
                error = "Component payload contains duplicate key '" + key + "'.";
                return false;
            }
        }
        return true;
    }

    const std::string* ComponentReader::Find(std::string_view key) const
    {
        const auto iterator = m_Entries.find(std::string(key));
        if (iterator == m_Entries.end())
            return nullptr;
        m_Used.insert(iterator->first);
        return &iterator->second;
    }

    bool ComponentReader::Has(std::string_view key) const
    {
        return m_Entries.find(std::string(key)) != m_Entries.end();
    }

    bool ComponentReader::GetBool(std::string_view key, bool& out) const
    {
        const std::string* value = Find(key);
        if (!value || (value->size() != 1) || ((*value)[0] != '0' && (*value)[0] != '1'))
            return false;
        out = (*value)[0] == '1';
        return true;
    }

    bool ComponentReader::GetInt(std::string_view key, std::int64_t& out) const
    {
        const std::string* value = Find(key);
        if (!value || value->empty())
            return false;
        std::int64_t parsed = 0;
        const auto result = std::from_chars(value->data(), value->data() + value->size(), parsed);
        if (result.ec != std::errc{} || result.ptr != value->data() + value->size())
            return false;
        out = parsed;
        return true;
    }

    bool ComponentReader::GetFloat(std::string_view key, float& out) const
    {
        const std::string* value = Find(key);
        if (!value)
            return false;
        return ParseFloatToken(*value, out);
    }

    bool ComponentReader::GetString(std::string_view key, std::string& out) const
    {
        const std::string* value = Find(key);
        if (!value)
            return false;
        out = *value;
        return true;
    }

    bool ComponentReader::GetAssetId(std::string_view key, Artnae::AssetId& out) const
    {
        const std::string* value = Find(key);
        if (!value)
            return false;
        if (*value == "-")
        {
            out = {};
            return true;
        }
        const auto parsed = Artnae::AssetId::Parse(*value);
        if (!parsed)
            return false;
        out = *parsed;
        return true;
    }

    bool ComponentReader::GetVector3(std::string_view key, Math::Vector3& out) const
    {
        const std::string* value = Find(key);
        if (!value)
            return false;
        float components[3]{};
        std::string_view remaining = *value;
        for (int index = 0; index < 3; ++index)
        {
            const std::size_t separator = remaining.find(',');
            if ((index < 2 && separator == std::string_view::npos) || (index == 2 && separator != std::string_view::npos))
                return false;
            const std::string_view token = index < 2 ? remaining.substr(0, separator) : remaining;
            if (!ParseFloatToken(token, components[index]))
                return false;
            if (index < 2)
                remaining.remove_prefix(separator + 1);
        }
        out = {components[0], components[1], components[2]};
        return true;
    }

    bool ComponentReader::GetQuaternion(std::string_view key, Math::Quaternion& out) const
    {
        const std::string* value = Find(key);
        if (!value)
            return false;
        float components[4]{};
        std::string_view remaining = *value;
        for (int index = 0; index < 4; ++index)
        {
            const std::size_t separator = remaining.find(',');
            if ((index < 3 && separator == std::string_view::npos) || (index == 3 && separator != std::string_view::npos))
                return false;
            const std::string_view token = index < 3 ? remaining.substr(0, separator) : remaining;
            if (!ParseFloatToken(token, components[index]))
                return false;
            if (index < 3)
                remaining.remove_prefix(separator + 1);
        }
        out = Math::Quaternion(components[0], components[1], components[2], components[3]);
        return true;
    }

    bool ComponentReader::Finish(std::string& error) const
    {
        for (const auto& [key, value] : m_Entries)
        {
            (void)value;
            if (m_Used.find(key) == m_Used.end())
            {
                error = "Component payload contains unknown key '" + key + "'.";
                return false;
            }
        }
        return true;
    }

    void RegisterComponentSerializer(ComponentSerializer serializer)
    {
        if (serializer.Name.empty() || !serializer.Save || !serializer.Load)
            throw std::invalid_argument("Component serializers require a name, save, and load function.");
        std::scoped_lock lock(SerializerMutex());
        Serializers()[serializer.Name] = std::move(serializer);
    }

    const ComponentSerializer* FindComponentSerializer(std::string_view name)
    {
        std::scoped_lock lock(SerializerMutex());
        const auto iterator = Serializers().find(std::string(name));
        return iterator == Serializers().end() ? nullptr : &iterator->second;
    }

    std::vector<const ComponentSerializer*> GetComponentSerializers()
    {
        std::scoped_lock lock(SerializerMutex());
        std::vector<const ComponentSerializer*> serializers;
        serializers.reserve(Serializers().size());
        for (const auto& [name, serializer] : Serializers())
        {
            (void)name;
            serializers.push_back(&serializer);
        }
        return serializers;
    }

    std::string EncodeComponentString(std::string_view text)
    {
        return Encode(text);
    }

    bool DecodeComponentString(std::string_view encoded, std::string& out, std::string& error)
    {
        return Decode(encoded, out, error);
    }
}
