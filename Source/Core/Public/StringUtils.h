#pragma once

#include "CoreHeader.h"

#include <optional>
#include <type_traits>

#include "Checker.h"
#include "CubeString.h"

namespace cube
{
    class StringUtils
    {
    public:
        StringUtils() = delete;
        ~StringUtils() = delete;

        template <typename IntType, StringViewable SrcString>
            requires std::is_integral_v<IntType>
        static std::optional<IntType> ToInteger(const SrcString& str, Uint32 base = 10)
        {
            if (base < 2 || base > 36)
            {
                CHECK_FORMAT(false, "Base must be in the range of 2 to 36. (Base: {0})", base);
                return std::nullopt;
            }

            auto strView = string_internal::ToStringView(str);
            using CharType = typename decltype(strView)::value_type;

            const CharType* srcCurrent = strView.data();
            const CharType* srcEnd = srcCurrent + strView.size();

            bool isNegative = false;
            if constexpr (std::is_signed_v<IntType>)
            {
                if (srcCurrent != srcEnd && (*srcCurrent == static_cast<CharType>('-') || *srcCurrent == static_cast<CharType>('+')))
                {
                    isNegative = (*srcCurrent == static_cast<CharType>('-'));
                    ++srcCurrent;
                }
            }

            using UnsignedType = std::make_unsigned_t<IntType>;

            UnsignedType absValue = 0;
            int digitCount = 0;
            while (srcCurrent != srcEnd)
            {
                CharType c = *srcCurrent;

                Uint32 digit;
                if (c >= static_cast<CharType>('0') && c <= static_cast<CharType>('9'))
                {
                    digit = static_cast<Uint32>(c - static_cast<CharType>('0'));
                }
                else if (c >= static_cast<CharType>('a') && c <= static_cast<CharType>('z'))
                {
                    digit = static_cast<Uint32>(c - static_cast<CharType>('a')) + 10;
                }
                else if (c >= static_cast<CharType>('A') && c <= static_cast<CharType>('Z'))
                {
                    digit = static_cast<Uint32>(c - static_cast<CharType>('A')) + 10;
                }
                else
                {
                    return std::nullopt;
                }

                if (digit >= base)
                {
                    return std::nullopt;
                }

                absValue = static_cast<UnsignedType>(absValue * base + digit);

                ++digitCount;
                ++srcCurrent;
            }

            if (digitCount == 0)
            {
                return std::nullopt;
            }

            return isNegative ? -static_cast<IntType>(absValue) : static_cast<IntType>(absValue);
        }
    };
} // namespace cube
