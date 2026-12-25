#pragma once

#include "date.hpp"
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>
using namespace std;

// the part of an event that is on one day. Only events with a time are used
struct CalendarEvent {
    string id;
    // the ID of the calendar that it is in
    string calendar;
    string title;
    string location;
    // opens the event in Google Calendar
    string link;
    Date date = {};
    TimeRange time = {};
};

// a calendar to show, from calendar.json
struct CalendarSource {
    string id;
    // can be empty
    string name;
    // the name of a theme color or a hex value, which can also be wrong
    string colour;

    // for messages
    string label() const { return name.empty() ? id : name; }
};

struct CalendarList {
    vector<CalendarSource> calendars;
    // false when the file can't be read, so that there is no way to know which
    // calendars were meant
    bool isValid = true;
    // what is wrong with the file, or empty
    string warning = "";
};

struct Month {
    int month, year;

    bool operator==(const Month &other) const;
    bool operator<(const Month &other) const;
};

using EventsByMonth = map<Month, vector<CalendarEvent>>;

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
    string message = "";
};

// Reads events from the Google Calendar API, and can't change anything there.
// Everything here waits for the network, so don't use it on the main thread.
// The folder has the client, the sign-in and the last events.
class GoogleCalendar {
  public:
    GoogleCalendar(const string &folder, function<bool()> isCancelled)
        : _folder(folder), _isCancelled(isCancelled) {}

    // Asks for access in the browser, and waits for the answer. onWaiting is
    // called once the browser is open.
    GoogleResult signIn(const function<void()> &onWaiting);

    // Replaces the events of a month. The ones of a calendar that can't be read
    // are kept.
    GoogleResult fetchMonth(const Month &month,
                            const vector<CalendarSource> &calendars,
                            vector<CalendarEvent> &events);

  private:
    struct Client {
        string id, secret;
    };
    struct Response {
        int status;
        string body;
    };

    const string _folder;
    const function<bool()> _isCancelled;
    // only kept in memory, since it is only valid for an hour
    string _accessToken;
    time_t _accessTokenExpiry = 0;

    GoogleResult loadClient(Client &client);
    // sends a form if there is one, and otherwise only reads
    GoogleResult request(const string &url, const string &form,
                         const string &accessToken, Response &response);
    GoogleResult requestToken(const string &form, string &refreshToken);
    GoogleResult refreshAccess();
    GoogleResult fetchCalendar(const CalendarSource &calendar,
                               const Month &month,
                               vector<CalendarEvent> &events);
};

// Reads calendar.json. When it doesn't exist but Google is set up, this creates
// it first, with the IDs from calendars.txt. It is never changed after that.
CalendarList loadCalendars(const string &folder);

// the ones from the last time, for the calendars that are still chosen
EventsByMonth loadEvents(const string &folder, const CalendarList &list);
bool saveEvents(const string &folder, const EventsByMonth &events);
