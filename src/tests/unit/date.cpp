#include <CZ/Core/CZDate.h>
#include <gtest/gtest.h>
#include <cstdlib>
#include <ctime>

using namespace CZ::CZDate;

namespace
{
    // Rules in the variable itself: they don't depend on the installed time zones
    struct Zone
    {
        explicit Zone(const char *tz) { setenv("TZ", tz, 1); tzset(); }
        ~Zone() { unsetenv("TZ"); tzset(); }
    };
}

TEST(Date, DayNumbers)
{
    EXPECT_EQ(DayNumber({ 1970, 1, 1 }), 0);
    EXPECT_EQ(DayNumber({ 2000, 3, 1 }), 11017);
    EXPECT_EQ(DayNumber({ 1969, 12, 31 }), -1);

    // Every day from the year -1 to 2500, one after the other
    Day last { FromDayNumber(-720000) };

    for (int64_t n = -719999; n < 194000; n++)
    {
        const Day day { FromDayNumber(n) };
        ASSERT_EQ(DayNumber(day), n);

        if (day.d == 1)
            ASSERT_EQ(last.d, DaysInMonth(last.y, last.m));
        else
            ASSERT_EQ(day, (Day { last.y, last.m, last.d + 1 }));

        last = day;
    }
}

TEST(Date, MonthsAndWeeks)
{
    EXPECT_TRUE(IsLeapYear(2000));
    EXPECT_TRUE(IsLeapYear(2024));
    EXPECT_FALSE(IsLeapYear(1900));
    EXPECT_EQ(AddMonths({ 2026, 1, 31 }, 1), (Day { 2026, 2, 28 }));
    EXPECT_EQ(AddMonths({ 2024, 1, 31 }, 1), (Day { 2024, 2, 29 }));
    EXPECT_EQ(AddMonths({ 2026, 12, 15 }, 1), (Day { 2027, 1, 15 }));
    EXPECT_EQ(AddMonths({ 2026, 1, 15 }, -1), (Day { 2025, 12, 15 }));
    EXPECT_EQ(AddMonths({ 2026, 1, 15 }, -25), (Day { 2023, 12, 15 }));
    EXPECT_EQ(WeekDay({ 2026, 12, 15 }), 2);
    EXPECT_EQ(WeekDay({ 1969, 12, 28 }), 0);
    EXPECT_EQ(WeekStart({ 2026, 12, 15 }), (Day { 2026, 12, 13 }));
    EXPECT_EQ(WeekStart({ 2026, 12, 15 }, 1), (Day { 2026, 12, 14 }));
    EXPECT_EQ(WeekStart({ 2026, 12, 13 }, 1), (Day { 2026, 12, 7 }));
}

TEST(Date, LocalTimes)
{
    const Zone zone { "EST5EDT,M3.2.0,M11.1.0" };
    const Day day { 2026, 12, 15 };
    const Time noon { LocalTime(day, 12 * 60) };
    EXPECT_EQ(noon, DayNumber(day) * 86400 + 17 * 3600);
    EXPECT_EQ(DayOf(noon), day);
    EXPECT_EQ(MinuteOf(noon), 12 * 60);

    // Other days
    EXPECT_EQ(DayOf(LocalTime(day, 1440)), (Day { 2026, 12, 16 }));
    EXPECT_EQ(DayOf(LocalTime(day, -1)), (Day { 2026, 12, 14 }));
    EXPECT_EQ(MinuteOf(LocalTime(day, -1)), 1439);
    EXPECT_EQ(DayOf(LocalTime(day, -1440)), (Day { 2026, 12, 14 }));

    // The clock changes: that day has 23 hours, times stay what the clock shows
    const Day change { 2026, 3, 8 };
    EXPECT_EQ(LocalTime(change, 1440) - LocalTime(change), 23 * 3600);
    EXPECT_EQ(MinuteOf(LocalTime(change, 10 * 60)), 10 * 60);
    EXPECT_EQ(MinuteOf(LocalTime(change, 1440 + 10 * 60)), 10 * 60);
}

TEST(Date, Formats)
{
    const Day day { 2026, 12, 5 };
    EXPECT_EQ(FormatDate(day), "Dec 5, 2026");
    EXPECT_EQ(FormatLongDate(day), "Saturday, December 5, 2026");
    EXPECT_EQ(FormatNumericDate(day), "05-12-2026");
    EXPECT_EQ(FormatTime(0), "12:00 AM");
    EXPECT_EQ(FormatTime(12 * 60), "12:00 PM");
    EXPECT_EQ(FormatTime(9 * 60 + 41), "9:41 AM");
    EXPECT_EQ(FormatTime(-1), "11:59 PM");
    EXPECT_EQ(FormatShortTime(10 * 60), "10 AM");
    EXPECT_EQ(FormatShortTime(22 * 60 + 30), "10:30 PM");
    EXPECT_EQ(FormatHour(12), "Noon");
    EXPECT_EQ(FormatHour(24), "12 AM");
    EXPECT_STREQ(MonthName(13), "December");
    EXPECT_STREQ(WeekDayShort(-1), "Sat");
}

TEST(Date, ParsedDates)
{
    const Day day { 2026, 12, 15 };

    for (const char *text : { "15-12-2026", "15/12/26", "15.12.2026", "2026-12-15", " 15 / 12 / 2026" })
        EXPECT_EQ(ParseDate(text), day) << text;

    for (const char *text : { "", "hello", "15-12", "15-12/2026", "31-02-2026", "29-02-2026", "00-01-2026", "01-13-2026", "15 12 2026" })
        EXPECT_FALSE(ParseDate(text)) << text;

    EXPECT_EQ(ParseDate("29-02-2024"), (Day { 2024, 2, 29 }));
}

TEST(Date, ParsedTimes)
{
    const std::pair<const char*, int> times[]
    {
        { "9:41 AM", 581 }, { "9:41pm", 1301 }, { "21:41", 1301 }, { "9 AM", 540 }, { "noon", 720 }, { "Midnight", 0 },
        { "12 AM", 0 }, { "12pm", 720 }, { "930", 570 }, { "0941", 581 }, { "941pm", 1301 }, { "9.30", 570 }, { "0:00", 0 }
    };

    for (const auto &[text, minutes] : times)
        EXPECT_EQ(ParseTime(text), minutes) << text;

    // Also what someone may type in a field by accident
    for (const char *text : { "", "pm", "24:00", "9:60", "13 PM", "0 AM", "9:", "9:41x", "-9:41", "99999999999", "9:99999999999", "99999999999:00" })
        EXPECT_FALSE(ParseTime(text)) << text;
}
