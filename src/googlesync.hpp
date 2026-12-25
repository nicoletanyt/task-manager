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
    GoogleSync(ftxui::App &app, AppState &state, const std::string &folder);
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
        std::vector<CalendarSource> calendars;
        // whether the user asked for it. Only then can the browser be opened
        bool isManual;
    };

    ftxui::App &_app;
    AppState &_state;
    // the last month that was requested, and the ones that are up to date
    std::optional<Month> _shownMonth;
    std::set<Month> _loadedMonths;
    CalendarList _calendars;

    // shared with the thread. Only the newest request matters
    std::mutex _mutex;
    std::condition_variable _changed;
    std::optional<Request> _pending;
    std::atomic<bool> _isStopped = false;
    std::atomic<bool> _isSigningIn = false;

    // only used by the thread
    const std::string _folder;
    GoogleCalendar _google;
    EventsByMonth _events;

    // last, since it uses the ones above
    std::thread _thread;

    Month chosenMonth() const;
    // shows what is wrong with the file, if anything
    void readCalendars();
    void request(bool isManual);
    bool shouldCancel();
    void run();
    void handle(const Request &request);
    void post(std::function<void()> change);
};
