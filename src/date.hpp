#pragma once

#include <ctime>
#include <optional>
#include <string>
#include <vector>
using namespace std;

inline const string DAY_LABELS[7] = {"Mon", "Tue", "Wed", "Thu",
                                     "Fri", "Sat", "Sun"};

// a calendar day, with the month from 1 to 12 and the full year
struct Date {
    int day, month, year;

    bool operator==(const Date &other) const;
    bool operator<(const Date &other) const;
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
string formatDate(const Date &date);
// weekday and DD/MM, with the year only when it isn't the current one
string formatShortDate(const Date &date, const Date &today);
string joinDates(const vector<Date> &dates);

// splits on commas and spaces
vector<string> splitDates(const string &input);
// only accepts a full DD/MM/YYYY date
optional<Date> parseDate(const string &input);
// also accepts DD/MM, DD or a weekday, meaning the next one from today onwards
optional<Date> parseDateInput(const string &input, const Date &today);
