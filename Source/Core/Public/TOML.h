#pragma once

#include "CubeString.h"

#include <functional>
#include <sstream>
#define TOML_EXCEPTIONS 0
#include "toml++/toml.hpp"

namespace cube
{
    class TOML
    {
    public:
        TOML() {}
        TOML(U8StringView str)
        {
            Parse(str);
        }
        ~TOML() {}

        void Parse(U8StringView str)
        {
            if (toml::parse_result result = toml::parse(str))
            {
                mTable = std::move(result).table();
            }
        }
        U8String Serialize() const
        {
            std::basic_ostringstream<AnsiCharacter> stream;
            stream << toml::toml_formatter{mTable};

            return String_Convert<U8String>(stream.str());
        }

        std::optional<bool> GetBoolean(AnsiStringView section, AnsiStringView key) const
        {
            return mTable.at_path(BuildPath(section, key)).value<bool>();
        }
        std::optional<Int64> GetInteger(AnsiStringView section, AnsiStringView key) const
        {
            return mTable.at_path(BuildPath(section, key)).value<Int64>();
        }
        std::optional<float> GetFloat(AnsiStringView section, AnsiStringView key) const
        {
            return mTable.at_path(BuildPath(section, key)).value<float>();
        }
        std::optional<String> GetString(AnsiStringView section, AnsiStringView key) const
        {
            std::optional<U8String> resU8 = mTable.at_path(BuildPath(section, key)).value<U8String>();

            return resU8.has_value() ? std::optional<String>(String_Convert<String>(resU8.value())) : std::optional<String>();
        }
        void IterateInSection(AnsiStringView section, std::function<void(AnsiStringView, StringView)>&& func) const
        {
            if (mTable.contains(section) && mTable.get(section)->is_table())
            {
                const toml::table* sectionTable = mTable.get(section)->as_table();

                for (auto& [key, value] : *sectionTable)
                {
                    if (value.is_string())
                    {
                        String valueStr = String_Convert<String>(value.as_string()->get());
                        func(key, valueStr);
                    }
                }
            }
        }

        void SetBoolean(AnsiStringView section, AnsiStringView key, bool value)
        {
            CreateOrGetSectionTable(section)->insert_or_assign(key, value);
        }
        void SetInteger(AnsiStringView section, AnsiStringView key, Int64 value)
        {
            CreateOrGetSectionTable(section)->insert_or_assign(key, value);
        }
        void SetFloat(AnsiStringView section, AnsiStringView key, float value)
        {
            CreateOrGetSectionTable(section)->insert_or_assign(key, value);
        }
        void SetString(AnsiStringView section, AnsiStringView key, StringView value)
        {
            CreateOrGetSectionTable(section)->insert_or_assign(key, String_Convert<U8String>(value));
        }

    private:
        AnsiString BuildPath(AnsiStringView section, AnsiStringView key) const
        {
            AnsiString path;
            if (!section.empty())
            {
                String_ConvertAndAppend(path, section);
                String_ConvertAndAppend(path, ".");
            }
            String_ConvertAndAppend(path, key);

            return path;
        }

        toml::table* CreateOrGetSectionTable(AnsiStringView section)
        {
            if (section.empty())
            {
                return &mTable;
            }

            if (!mTable.contains(section) || !mTable.get(section)->is_table())
            {
                mTable.insert_or_assign(section, toml::table{});
            }

            return mTable.get(section)->as_table();
        }

        toml::table mTable;
    };
} // namespace cube
