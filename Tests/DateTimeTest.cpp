#include <gtest/gtest.h>

#include "DateTime.h"
#include "Format.h"

using namespace cube;

// ===== Construction / components =====

TEST(DateTimeTest, DefaultIsUnixEpoch)
{
    DateTime t;

    EXPECT_EQ(t.GetYear(), 1970);
    EXPECT_EQ(t.GetMonth(), 1);
    EXPECT_EQ(t.GetDay(), 1);
    EXPECT_EQ(t.GetHour(), 0);
    EXPECT_EQ(t.GetMinute(), 0);
    EXPECT_EQ(t.GetSecond(), 0);
    EXPECT_EQ(t.GetMillisecond(), 0);
    EXPECT_EQ(t.GetTotalMilliseconds(), 0);
}

TEST(DateTimeTest, ComponentsToTotalMilliseconds)
{
    EXPECT_EQ(DateTime(1970, 1, 1, 0, 0, 0, 0).GetTotalMilliseconds(), 0);
    EXPECT_EQ(DateTime(2000, 1, 1, 0, 0, 0, 0).GetTotalMilliseconds(), 946684800000);
    EXPECT_EQ(DateTime(2024, 2, 29, 12, 34, 56, 789).GetTotalMilliseconds(), 1709210096789);
    EXPECT_EQ(DateTime(1969, 12, 31, 23, 59, 59, 999).GetTotalMilliseconds(), -1);
    EXPECT_EQ(DateTime(1969, 12, 31, 0, 0, 0, 0).GetTotalMilliseconds(), -86400000);
}

TEST(DateTimeTest, TotalMillisecondsToComponents)
{
    DateTime t(1709210096789);

    EXPECT_EQ(t.GetYear(), 2024);
    EXPECT_EQ(t.GetMonth(), 2);
    EXPECT_EQ(t.GetDay(), 29);
    EXPECT_EQ(t.GetHour(), 12);
    EXPECT_EQ(t.GetMinute(), 34);
    EXPECT_EQ(t.GetSecond(), 56);
    EXPECT_EQ(t.GetMillisecond(), 789);

    DateTime negative(-1);

    EXPECT_EQ(negative.GetYear(), 1969);
    EXPECT_EQ(negative.GetMonth(), 12);
    EXPECT_EQ(negative.GetDay(), 31);
    EXPECT_EQ(negative.GetHour(), 23);
    EXPECT_EQ(negative.GetMinute(), 59);
    EXPECT_EQ(negative.GetSecond(), 59);
    EXPECT_EQ(negative.GetMillisecond(), 999);
}

TEST(DateTimeTest, ComponentRoundTrip)
{
    DateTime t(9999, 12, 31, 23, 59, 59, 999);
    DateTime roundTripped(t.GetTotalMilliseconds());

    EXPECT_EQ(roundTripped.GetYear(), 9999);
    EXPECT_EQ(roundTripped.GetMonth(), 12);
    EXPECT_EQ(roundTripped.GetDay(), 31);
    EXPECT_EQ(roundTripped.GetHour(), 23);
    EXPECT_EQ(roundTripped.GetMinute(), 59);
    EXPECT_EQ(roundTripped.GetSecond(), 59);
    EXPECT_EQ(roundTripped.GetMillisecond(), 999);
    EXPECT_EQ(roundTripped.GetTotalMilliseconds(), t.GetTotalMilliseconds());
}

// ===== String conversion =====

TEST(DateTimeTest, ToString)
{
    EXPECT_TRUE(DateTime(2026, 12, 30, 14, 30, 59, 123).ToString() == CUBE_T("2026-12-30T14:30:59.123Z"));
    EXPECT_TRUE(DateTime().ToString() == CUBE_T("1970-01-01T00:00:00.000Z"));
    EXPECT_TRUE(DateTime(-1).ToString() == CUBE_T("1969-12-31T23:59:59.999Z"));

    EXPECT_TRUE(DateTime(2026, 12, 30, 14, 30, 59, 123).ToString<AnsiString>() == "2026-12-30T14:30:59.123Z");
    EXPECT_TRUE(DateTime(2024, 2, 29, 12, 34, 56, 789).ToString<AnsiString>() == "2024-02-29T12:34:56.789Z");
}

TEST(DateTimeTest, StringConstruction)
{
    DateTime parsed(CUBE_T("2024-02-29T12:34:56.789Z"));

    EXPECT_EQ(parsed.GetYear(), 2024);
    EXPECT_EQ(parsed.GetMonth(), 2);
    EXPECT_EQ(parsed.GetDay(), 29);
    EXPECT_EQ(parsed.GetHour(), 12);
    EXPECT_EQ(parsed.GetMinute(), 34);
    EXPECT_EQ(parsed.GetSecond(), 56);
    EXPECT_EQ(parsed.GetMillisecond(), 789);
    EXPECT_EQ(parsed.GetTotalMilliseconds(), 1709210096789);
}

TEST(DateTimeTest, LeapYearStringConstruction)
{
    DateTime leapDay(CUBE_T("2024-02-29T00:00:00.000Z"));
    EXPECT_EQ(leapDay.GetDay(), 29);

    // Divisible by 400
    DateTime leapDayOf400(CUBE_T("2000-02-29T00:00:00.000Z"));
    EXPECT_EQ(leapDayOf400.GetDay(), 29);
}

TEST(DateTimeTest, StringRoundTrip)
{
    DateTime t(2026, 12, 30, 14, 30, 59, 123);

    DateTime roundTripped(t.ToString());

    EXPECT_EQ(roundTripped.GetTotalMilliseconds(), t.GetTotalMilliseconds());
    EXPECT_TRUE(roundTripped == t);
    EXPECT_TRUE(roundTripped.ToString() == t.ToString());
}

// ===== Formatting (fmt) =====

TEST(DateTimeTest, Format)
{
    DateTime t(2026, 12, 30, 14, 30, 59, 123);

    EXPECT_TRUE(Format<String>(CUBE_T("{0}"), t) == CUBE_T("2026-12-30T14:30:59.123Z"));
    EXPECT_TRUE(Format<AnsiString>("{0}", t) == "2026-12-30T14:30:59.123Z");
    EXPECT_TRUE(Format<AnsiString>("Date: {0}", t) == "Date: 2026-12-30T14:30:59.123Z");
}

// ===== Comparison =====

TEST(DateTimeTest, Comparison)
{
    DateTime a(2000, 1, 1, 0, 0, 0, 0);
    DateTime b(2024, 2, 29, 12, 34, 56, 789);
    DateTime bSame(2024, 2, 29, 12, 34, 56, 789);
    DateTime bNextMillisecond(2024, 2, 29, 12, 34, 56, 790);

    EXPECT_TRUE(a < b);
    EXPECT_TRUE(a <= b);
    EXPECT_TRUE(a != b);
    EXPECT_TRUE(b > a);
    EXPECT_TRUE(b >= a);
    EXPECT_TRUE(b == bSame);
    EXPECT_TRUE(b != bNextMillisecond);
    EXPECT_TRUE(b < bNextMillisecond);
}

// ===== Size =====

TEST(DateTimeTest, PackedSize)
{
    EXPECT_EQ(sizeof(DateTime), 16);
}
