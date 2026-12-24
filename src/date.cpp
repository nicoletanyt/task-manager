#include "date.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <tuple>

bool Date::operator==(const Date &other) const {
    return day == other.day && month == other.month && year == other.year;
}

bool Date::operator<(const Date &other) const {
    return tie(year, month, day) < tie(other.year, other.month, other.day);
}

Date toDate(const tm &time) {
    return {time.tm_mday, time.tm_mon + 1, time.tm_year + 1900};
}

int getDaysInMonth(int month, int year) {
    if (month == 2) {
        bool isLeap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
        return isLeap ? 29 : 28;
    }
    return month == 4 || month == 6 || month == 9 || month == 11 ? 30 : 31;
}

Date addMonths(Date date, int months) {
    int total = date.year * 12 + (date.month - 1) + months;
    date.year = total / 12;
    date.month = total % 12 + 1;
    date.day = min(date.day, getDaysInMonth(date.month, date.year));
    return date;
}

Date nextDay(Date date) {
    if (date.day < getDaysInMonth(date.month, date.year)) {
        date.day++;
        return date;
    }
    date.day = 1;
    return addMonths(date, 1);
}

Date previousDay(Date date) {
    if (date.day > 1) {
        date.day--;
        return date;
    }
    date = addMonths(date, -1);
    date.day = getDaysInMonth(date.month, date.year);
    return date;
}

int getWeekday(const Date &date) {
    tm time = {};
    time.tm_mday = date.day;
    time.tm_mon = date.month - 1;
    time.tm_year = date.year - 1900;
    time.tm_hour = 12; // midnight may not exist when the clocks change
    time.tm_isdst = -1;
    mktime(&time);
    return (time.tm_wday + 6) % 7;
}

string formatDate(const Date &date) {
    char buffer[40];
    snprintf(buffer, sizeof(buffer), "%02d/%02d/%04d", date.day, date.month,
             date.year);
    return buffer;
}

string formatShortDate(const Date &date, const Date &today) {
    string formatted = formatDate(date);
    if (date.year == today.year)
        formatted = formatted.substr(0, 5);
    return DAY_LABELS[getWeekday(date)] + " " + formatted;
}

string joinDates(const vector<Date> &dates) {
    string joined;
    for (const Date &date : dates)
        joined += (joined.empty() ? "" : ", ") + formatDate(date);
    return joined;
}

vector<string> splitDates(const string &input) {
    vector<string> tokens;
    string token;
    for (char c : input + ",") {
        if (c != ',' && !isspace((unsigned char)c)) {
            token += c;
        } else if (!token.empty()) {
            tokens.push_back(token);
            token = "";
        }
    }
    return tokens;
}

// the numbers between slashes, or nothing if any part isn't a number
static vector<int> parseParts(const string &input) {
    vector<int> parts;
    string part;
    for (char c : input + "/") {
        if (isdigit((unsigned char)c) && part.size() < 4) {
            part += c;
        } else if (c == '/' && !part.empty()) {
            parts.push_back(stoi(part));
            part = "";
        } else {
            return {};
        }
    }
    return parts;
}

optional<Date> parseDate(const string &input) {
    vector<int> parts = parseParts(input);
    if (parts.size() != 3)
        return nullopt;

    Date date = {parts[0], parts[1], parts[2]};
    if (date.year < 100)
        date.year += 2000;
    if (date.year < 1900 || date.month < 1 || date.month > 12 || date.day < 1 ||
        date.day > getDaysInMonth(date.month, date.year))
        return nullopt;
    return date;
}

// "mon" or anything longer that spells out the day, such as "monday"
static optional<int> parseWeekday(string input) {
    static const string DAY_NAMES[7] = {"monday", "tuesday",  "wednesday",
                                        "thursday", "friday", "saturday",
                                        "sunday"};
    for (char &c : input)
        c = tolower((unsigned char)c);
    for (int i = 0; i < 7; i++) {
        if (input.size() >= 3 && DAY_NAMES[i].rfind(input, 0) == 0)
            return i;
    }
    return nullopt;
}

optional<Date> parseDateInput(const string &input, const Date &today) {
    if (optional<Date> date = parseDate(input))
        return date;

    optional<int> wantedWeekday = parseWeekday(input);
    vector<int> parts = parseParts(input);
    if (!wantedWeekday && (parts.empty() || parts.size() > 2))
        return nullopt;

    // 29/02 can be up to 8 years away
    Date date = today;
    int weekday = getWeekday(today);
    while (date.year <= today.year + 8) {
        bool matches = wantedWeekday
                           ? weekday == *wantedWeekday
                           : date.day == parts[0] && (parts.size() == 1 ||
                                                      date.month == parts[1]);
        if (matches)
            return date;

        weekday = (weekday + 1) % 7;
        date = nextDay(date);
    }
    return nullopt;
}
