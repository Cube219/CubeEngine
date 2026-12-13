#pragma once

#include "CoreHeader.h"

#include "Checker.h"
#include "CubeString.h"
#include "Format.h"

namespace cube
{
    class DateTime
    {
    public:
        DateTime()
        {
            UpdateComponents();
        }

        // Milliseconds since 1970-01-01T00:00:00.000Z.
        explicit DateTime(Int64 totalMilliseconds)
            : mTotalMilliseconds(totalMilliseconds)
        {
            CHECK_FORMAT(totalMilliseconds >= GetMinTotalMilliseconds() && totalMilliseconds <= GetMaxTotalMilliseconds(),
                "Total milliseconds {0} is out of the representable range. ({1} ~ {2})",
                totalMilliseconds, GetMinTotalMilliseconds(), GetMaxTotalMilliseconds());

            UpdateComponents();
        }

        DateTime(Int32 year, Int32 month, Int32 day, Int32 hour, Int32 minute, Int32 second, Int32 millisecond = 0)
        {
            CHECK_FORMAT(IsValidComponents(year, month, day, hour, minute, second, millisecond),
                "Invalid DateTime components. (Year: {0}, Month: {1}, Day: {2}, Hour: {3}, Minute: {4}, Second: {5}, Millisecond: {6})",
                year, month, day, hour, minute, second, millisecond);

            mTotalMilliseconds = GetDaysFromDate(year, month, day) * MillisecondsPerDay + hour * MillisecondsPerHour + minute * MillisecondsPerMinute + second * MillisecondsPerSecond + millisecond;

            UpdateComponents();
        }

        // Format: yyyy-MM-ddTHH:mm:ss.fffZ
        DateTime(StringView str)
        {
            ParseFromString(str);
        }

        Int64 GetTotalMilliseconds() const { return mTotalMilliseconds; }

        Int32 GetYear() const { return static_cast<Int32>(mYear); }
        Int32 GetMonth() const { return static_cast<Int32>(mMonth); }
        Int32 GetDay() const { return static_cast<Int32>(mDay); }
        Int32 GetHour() const { return static_cast<Int32>(mHour); }
        Int32 GetMinute() const { return static_cast<Int32>(mMinute); }
        Int32 GetSecond() const { return static_cast<Int32>(mSecond); }
        Int32 GetMillisecond() const { return static_cast<Int32>(mMillisecond); }

        template<typename StringType = String>
        StringType ToString() const { return FormatToString<StringType>(); }

        bool operator==(const DateTime& rhs) const { return mTotalMilliseconds == rhs.mTotalMilliseconds; }
        bool operator!=(const DateTime& rhs) const { return mTotalMilliseconds != rhs.mTotalMilliseconds; }
        bool operator<(const DateTime& rhs) const { return mTotalMilliseconds < rhs.mTotalMilliseconds; }
        bool operator<=(const DateTime& rhs) const { return mTotalMilliseconds <= rhs.mTotalMilliseconds; }
        bool operator>(const DateTime& rhs) const { return mTotalMilliseconds > rhs.mTotalMilliseconds; }
        bool operator>=(const DateTime& rhs) const { return mTotalMilliseconds >= rhs.mTotalMilliseconds; }

    private:
        static constexpr Int32 MaxYear = 9999;

        static constexpr Int64 MillisecondsPerSecond = 1000;
        static constexpr Int64 MillisecondsPerMinute = 60 * MillisecondsPerSecond;
        static constexpr Int64 MillisecondsPerHour = 60 * MillisecondsPerMinute;
        static constexpr Int64 MillisecondsPerDay = 24 * MillisecondsPerHour;

        // yyyy-MM-ddTHH:mm:ss.fffZ
        static constexpr Uint64 StringLength = 24;

        static constexpr Int64 GetMinTotalMilliseconds()
        {
            return GetDaysFromDate(0, 1, 1) * MillisecondsPerDay;
        }

        static constexpr Int64 GetMaxTotalMilliseconds()
        {
            return GetDaysFromDate(MaxYear, 12, 31) * MillisecondsPerDay + MillisecondsPerDay - 1;
        }

        // Use Howard Hinnant's date algorithm.
        // https://howardhinnant.github.io/date_algorithms.html

        // Days from 1970-01-01 (Unix epoch) to the given date.
        static constexpr Int64 GetDaysFromDate(Int32 year, Int32 month, Int32 day)
        {
            Int64 y = year - (month <= 2 ? 1 : 0);
            const Int64 era = (y >= 0 ? y : y - 399) / 400;
            const Int32 yearOfEra = static_cast<Int32>(y - era * 400);                            // [0, 399]
            const Int32 dayOfYear = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;     // [0, 365]
            const Int32 dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear; // [0, 146096]

            return era * 146097 + dayOfEra - 719468;
        }

        // The inverse of GetDaysFromDate.
        static constexpr void GetDateFromDays(Int64 days, Int32& outYear, Int32& outMonth, Int32& outDay)
        {
            days += 719468;
            const Int64 era = (days >= 0 ? days : days - 146096) / 146097;
            const Int32 dayOfEra = static_cast<Int32>(days - era * 146097);                                    // [0, 146096]
            const Int32 yearOfEra = (dayOfEra - dayOfEra / 1460 + dayOfEra / 36524 - dayOfEra / 146096) / 365; // [0, 399]
            const Int64 y = era * 400 + yearOfEra;
            const Int32 dayOfYear = dayOfEra - (365 * yearOfEra + yearOfEra / 4 - yearOfEra / 100); // [0, 365]
            const Int32 monthOfMarch = (5 * dayOfYear + 2) / 153;                                   // [0, 11]
            const Int32 dayOfMonth = dayOfYear - (153 * monthOfMarch + 2) / 5 + 1;                  // [1, 31]
            const Int32 month = monthOfMarch + (monthOfMarch < 10 ? 3 : -9);                        // [1, 12]

            outYear = static_cast<Int32>(y + (month <= 2 ? 1 : 0));
            outMonth = month;
            outDay = dayOfMonth;
        }

        static constexpr bool IsLeapYear(Int32 year)
        {
            return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
        }

        static constexpr Int32 GetDaysInMonth(Int32 year, Int32 month)
        {
            constexpr Int32 daysInMonth[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

            if (month == 2 && IsLeapYear(year))
            {
                return 29;
            }
            return daysInMonth[month - 1];
        }

        static constexpr bool IsValidComponents(Int32 year, Int32 month, Int32 day,
            Int32 hour, Int32 minute, Int32 second, Int32 millisecond)
        {
            if (year < 0 || year > MaxYear)
            {
                return false;
            }
            if (month < 1 || month > 12)
            {
                return false;
            }
            if (day < 1 || day > GetDaysInMonth(year, month))
            {
                return false;
            }
            if (hour < 0 || hour > 23)
            {
                return false;
            }
            if (minute < 0 || minute > 59)
            {
                return false;
            }
            if (second < 0 || second > 59)
            {
                return false;
            }
            if (millisecond < 0 || millisecond > 999)
            {
                return false;
            }
            return true;
        }

        void UpdateComponents()
        {
            // Floor division to make the remainder non-negative
            Int64 days = mTotalMilliseconds / MillisecondsPerDay;
            Int64 millisecondsInDay = mTotalMilliseconds % MillisecondsPerDay;
            if (millisecondsInDay < 0)
            {
                millisecondsInDay += MillisecondsPerDay;
                days -= 1;
            }

            Int32 year = 0;
            Int32 month = 0;
            Int32 day = 0;
            GetDateFromDays(days, year, month, day);

            mYear = static_cast<Uint64>(year);
            mMonth = static_cast<Uint64>(month);
            mDay = static_cast<Uint64>(day);
            mHour = static_cast<Uint64>(millisecondsInDay / MillisecondsPerHour);
            mMinute = static_cast<Uint64>((millisecondsInDay % MillisecondsPerHour) / MillisecondsPerMinute);
            mSecond = static_cast<Uint64>((millisecondsInDay % MillisecondsPerMinute) / MillisecondsPerSecond);
            mMillisecond = static_cast<Uint64>(millisecondsInDay % MillisecondsPerSecond);
        }

        template <typename StringType>
        StringType FormatToString() const
        {
            using Char = typename StringType::value_type;

            StringType result;
            result.resize(StringLength);
            Char* buffer = result.data();

            auto WriteDigitsToBuffer = [&](Uint32 index, Uint32 count, Int32 value)
            {
                for (Uint32 i = count; i > 0; --i)
                {
                    buffer[index + i - 1] = static_cast<Char>(static_cast<Int32>('0') + value % 10);
                    value /= 10;
                }
            };

            WriteDigitsToBuffer(0, 4, GetYear());
            buffer[4] = static_cast<Char>('-');
            WriteDigitsToBuffer(5, 2, GetMonth());
            buffer[7] = static_cast<Char>('-');
            WriteDigitsToBuffer(8, 2, GetDay());
            buffer[10] = static_cast<Char>('T');
            WriteDigitsToBuffer(11, 2, GetHour());
            buffer[13] = static_cast<Char>(':');
            WriteDigitsToBuffer(14, 2, GetMinute());
            buffer[16] = static_cast<Char>(':');
            WriteDigitsToBuffer(17, 2, GetSecond());
            buffer[19] = static_cast<Char>('.');
            WriteDigitsToBuffer(20, 3, GetMillisecond());
            buffer[23] = static_cast<Char>('Z');

            return result;
        }

        template <typename Char>
        void ParseFromString(std::basic_string_view<Char> str)
        {
            bool success = true;
            if (str.size() == StringLength)
            {
                const Char* data = str.data();

                auto ParseDigits = [&](Uint32 index, Uint32 count) -> Int32
                {
                    Int32 value = 0;
                    for (Uint32 i = 0; i < count; ++i)
                    {
                        const Char c = str[index + i];
                        if (c < static_cast<Char>('0') || c > static_cast<Char>('9'))
                        {
                            return -1;
                        }
                        value = value * 10 + static_cast<Int32>(c) - static_cast<Int32>('0');
                    }

                    return value;
                };

                Int32 year = ParseDigits(0, 4);
                success &= (str[4] == static_cast<Char>('-'));
                Int32 month = ParseDigits(5, 2);
                success &= (str[7] == static_cast<Char>('-'));
                Int32 day = ParseDigits(8, 2);
                success &= (str[10] == static_cast<Char>('T'));
                Int32 hour = ParseDigits(11, 2);
                success &= (str[13] == static_cast<Char>(':'));
                Int32 minute = ParseDigits(14, 2);
                success &= (str[16] == static_cast<Char>(':'));
                Int32 second = ParseDigits(17, 2);
                success &= (str[19] == static_cast<Char>('.'));
                Int32 millisecond = ParseDigits(20, 3);
                success &= (str[23] == static_cast<Char>('Z'));

                success &= IsValidComponents(year, month, day, hour, minute, second, millisecond);

                if (success)
                {
                    mTotalMilliseconds = GetDaysFromDate(year, month, day) * MillisecondsPerDay + hour * MillisecondsPerHour + minute * MillisecondsPerMinute + second * MillisecondsPerSecond + millisecond;

                    UpdateComponents();
                }
            }
            else
            {
                success = false;
            }

            CHECK_FORMAT(success, "Failed to parse DateTime from string.");
        }

        // Milliseconds since 1970-01-01T00:00:00.000Z.
        Int64 mTotalMilliseconds = 0;

        Uint64 mMillisecond : 10;
        Uint64 mSecond : 6;
        Uint64 mMinute : 6;
        Uint64 mHour : 5;
        Uint64 mDay : 5;
        Uint64 mMonth : 4;
        Uint64 mYear : 14;
    };
} // namespace cube

namespace fmt
{
    using namespace cube;

    template <typename Char>
    struct formatter<DateTime, Char> : cube_formatter<Char>
    {
        template <typename FormatContext>
        auto format(const DateTime& datetime, FormatContext& ctx) const
        {
            return cube_formatter<Char>::cube_format(ctx, CUBE_T("{0:04}-{1:02}-{2:02}T{3:02}:{4:02}:{5:02}.{6:03}Z"),
                datetime.GetYear(), datetime.GetMonth(), datetime.GetDay(),
                datetime.GetHour(), datetime.GetMinute(), datetime.GetSecond(), datetime.GetMillisecond());
        }
    };
} // namespace fmt
