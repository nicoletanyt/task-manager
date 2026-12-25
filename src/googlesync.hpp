#pragma once

#include "google.hpp"
#include "shared.hpp"
#include <atomic>
#include <condition_variable>
#include <ftxui/component/app.hpp>
#include <mutex>
#include <set>
#include <thread>

// Fetches events in the background, and puts them in the state. Only the thread
// that runs the app uses the state, so the results are posted to it. The work
// stops when this goes out of scope.
class GoogleSync {
  public:
    GoogleSync(App &app, AppState &state, const string &folder);
    ~GoogleSync();

    // Fetches the month of the chosen day if it isn't loaded yet. Call it after
    // anything that can change the day.
    void update();
    // Reads calendar.json and fetches the month again, and signs in first if that
    // is needed
    void refresh();

  private:
    struct Request {
        Month month;
        vector<CalendarSource> calendars;
        // whether the user asked for it. Only then can the browser be opened
        bool isManual;
    };

    App &_app;
    AppState &_state;
    // the last month that was requested, and the ones that are up to date
    optional<Month> _shownMonth;
    set<Month> _loadedMonths;
    CalendarList _calendars;

    // shared with the thread. Only the newest request matters
    mutex _mutex;
    condition_variable _changed;
    optional<Request> _pending;
    atomic<bool> _isStopped = false;
    atomic<bool> _isSigningIn = false;

    // only used by the thread
    const string _folder;
    GoogleCalendar _google;
    EventsByMonth _events;

    // last, since it uses the ones above
    thread _thread;

    Month chosenMonth() const;
    // shows what is wrong with the file, if anything
    void readCalendars();
    void request(bool isManual);
    bool shouldCancel();
    void run();
    void handle(const Request &request);
    void post(function<void()> change);
};
