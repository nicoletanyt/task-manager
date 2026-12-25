#pragma once

#include "date.hpp"
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

// the part of an event that is on one day. Only events with a time are used
struct CalendarEvent {
    std::string id;
    // the ID of the calendar that it is in
    std::string calendar;
    std::string title;
    std::string location;
    // opens the event in Google Calendar
    std::string link;
    Date date = {};
    TimeRange time = {};
};

// a calendar to show, from calendar.json
struct CalendarSource {
    std::string id;
    // can be empty
    std::string name;
    // the name of a theme color or a hex value, which can also be wrong
    std::string colour;

    // for messages
    std::string label() const { return name.empty() ? id : name; }
};

struct CalendarList {
    std::vector<CalendarSource> calendars;
    // false when the file can't be read, so that there is no way to know which
    // calendars were meant
    bool isValid = true;
    // what is wrong with the file, or empty
    std::string warning = "";
};

struct Month {
    int month, year;

    bool operator==(const Month &other) const;
    bool operator<(const Month &other) const;
};

using EventsByMonth = std::map<Month, std::vector<CalendarEvent>>;

enum class GoogleStatus {
    Ok,
    // the app was closed, or there is something else to do first
    Cancelled,
    // there is no client.json
    NotSetUp,
    NeedsSignIn,
    Failed
};

struct GoogleResult {
    GoogleStatus status;
    // to show to the user, unless the status is Ok or Cancelled
    std::string message = "";
};

// Reads events from the Google Calendar API, and can't change anything there.
// Everything here waits for the network, so don't use it on the main thread.
// The folder has the client, the sign-in and the last events.
class GoogleCalendar {
  public:
    GoogleCalendar(const std::string &folder, std::function<bool()> isCancelled)
        : _folder(folder), _isCancelled(isCancelled) {}

    // Asks for access in the browser, and waits for the answer. onWaiting is
    // called once the browser is open.
    GoogleResult signIn(const std::function<void()> &onWaiting);

    // Replaces the events of a month. The ones of a calendar that can't be read
    // are kept.
    GoogleResult fetchMonth(const Month &month,
                            const std::vector<CalendarSource> &calendars,
                            std::vector<CalendarEvent> &events);

  private:
    struct Client {
        std::string id, secret;
    };
    struct Response {
        int status;
        std::string body;
    };

    const std::string _folder;
    const std::function<bool()> _isCancelled;
    // only kept in memory, since it is only valid for an hour
    std::string _accessToken;
    time_t _accessTokenExpiry = 0;

    GoogleResult loadClient(Client &client);
    // sends a form if there is one, and otherwise only reads
    GoogleResult request(const std::string &url, const std::string &form,
                         const std::string &accessToken, Response &response);
    GoogleResult requestToken(const std::string &form,
                              std::string &refreshToken);
    GoogleResult refreshAccess();
    GoogleResult fetchCalendar(const CalendarSource &calendar,
                               const Month &month,
                               std::vector<CalendarEvent> &events);
};

// Reads calendar.json. When it doesn't exist but Google is set up, this creates
// it first, with the IDs from calendars.txt. It is never changed after that.
CalendarList loadCalendars(const std::string &folder);

// the ones from the last time, for the calendars that are still chosen
EventsByMonth loadEvents(const std::string &folder, const CalendarList &list);
bool saveEvents(const std::string &folder, const EventsByMonth &events);
