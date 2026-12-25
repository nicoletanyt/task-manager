#pragma once

#include <ctime>
#include <functional>
#include <optional>
#include <string>
#include <vector>

inline const std::string DAY_LABELS[7] = {"Mon", "Tue", "Wed", "Thu",
                                     "Fri", "Sat", "Sun"};

const int MINUTES_IN_DAY = 24 * 60;

// a calendar day, with the month from 1 to 12 and the full year
struct Date {
    int day, month, year;

    bool operator==(const Date &other) const;
    bool operator<(const Date &other) const;
};

// minutes from midnight, where the end is after the start and at most 24:00
struct TimeRange {
    int start, end;

    bool operator==(const TimeRange &other) const;
    bool operator<(const TimeRange &other) const;
};

// a day planned for working on something, and optionally the time on that day
struct Session {
    Date date;
    std::optional<TimeRange> time = std::nullopt;

    bool operator==(const Session &other) const;
    // by day, and then by time. The ones without a time are first
    bool operator<(const Session &other) const;
};

Date toDate(const tm &time);
int getDaysInMonth(int month, int year);
Date nextDay(Date date);
Date previousDay(Date date);
// the same day in another month, or its last day when that month is shorter
Date addMonths(Date date, int months);
// index into DAY_LABELS
int getWeekday(const Date &date);

// DD/MM/YYYY
std::string formatDate(const Date &date);
// weekday and DD/MM, with the year only when it isn't the current one
std::string formatShortDate(const Date &date, const Date &today);
// HH:MM
std::string formatTime(int minutes);
// HH:MM-HH:MM
std::string formatTimeRange(const TimeRange &time);
// such as 45m, 2h or 1h 30m
std::string formatDuration(int minutes);
// the full date, followed by the time if it has one
std::string formatSession(const Session &session);
std::string joinSessions(const std::vector<Session> &sessions);

// splits on commas and spaces
std::vector<std::string> splitDates(const std::string &input);
// only accepts a full DD/MM/YYYY date
std::optional<Date> parseDate(const std::string &input);
// also accepts DD/MM, DD or a weekday, meaning the next one from today onwards
std::optional<Date> parseDateInput(const std::string &input, const Date &today);
// H-H or HH:MM-HH:MM
std::optional<TimeRange> parseTimeRange(const std::string &input);
// Reads dates, each followed by any number of times on that day. Times before
// the first date are on the default day, if there is one. Returns nothing and
// sets the error if any part isn't valid.
std::optional<std::vector<Session>>
parseSessions(const std::string &input,
              const std::function<std::optional<Date>(const std::string &)> &parseDay,
              const std::optional<Date> &defaultDay, std::string &error);
