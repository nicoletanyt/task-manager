#include "googlesync.hpp"
#include "theme.hpp"
#include <chrono>
using namespace std;
using namespace ftxui;

// moving through the months quickly only fetches the last one
const chrono::milliseconds SETTLE_TIME(300);

GoogleSync::GoogleSync(App &app, AppState &state, const string &folder)
    : _app(app), _state(state), _folder(folder),
      _google(folder, [this] { return shouldCancel(); }) {
    readCalendars();
    _events = loadEvents(folder, _calendars);
    _state.events = _events;
    _thread = thread([this] { run(); });
    update();
}

GoogleSync::~GoogleSync() {
    {
        lock_guard<mutex> lock(_mutex);
        _isStopped = true;
    }
    _changed.notify_one();
    _thread.join();
}

Month GoogleSync::chosenMonth() const {
    return {_state.chosenDay.month, _state.chosenDay.year};
}

void GoogleSync::readCalendars() {
    _calendars = loadCalendars(_folder);
    for (const CalendarSource &calendar : _calendars.calendars) {
        if (!calendar.colour.empty() && !theme::parseColor(calendar.colour))
            _calendars.warning = "Unknown colour for " + calendar.label() +
                                 ": " + calendar.colour;
    }
    if (!_calendars.warning.empty())
        _state.notification.show(NotificationType::Error, _calendars.warning);
    // keep the names and colors of the saved events while it isn't valid
    if (_calendars.isValid)
        _state.calendars = _calendars.calendars;
}

void GoogleSync::update() {
    Month month = chosenMonth();
    if (_shownMonth && *_shownMonth == month)
        return;
    _shownMonth = month;
    if (_loadedMonths.count(month) == 0) {
        request(false);
        return;
    }
    // nothing to fetch, and no need for a month that was only passed by
    lock_guard<mutex> lock(_mutex);
    if (_pending && !_pending->isManual)
        _pending = nullopt;
}

void GoogleSync::refresh() {
    // the other months can have changed too, so fetch them again when shown
    _loadedMonths.clear();
    readCalendars();
    request(true);
}

void GoogleSync::request(bool isManual) {
    // fetching without the calendars would remove all of the events
    if (!_calendars.isValid)
        return;
    {
        lock_guard<mutex> lock(_mutex);
        // don't forget that the user asked, if that hasn't been handled yet
        if (_pending && _pending->isManual)
            isManual = true;
        _pending = Request{chosenMonth(), _calendars.calendars, isManual};
    }
    _changed.notify_one();
}

// a sign-in that was left open in the browser can be started again
bool GoogleSync::shouldCancel() {
    if (_isStopped)
        return true;
    if (!_isSigningIn)
        return false;
    lock_guard<mutex> lock(_mutex);
    return _pending && _pending->isManual;
}

// changes the state on the thread of the app, and then draws it
void GoogleSync::post(function<void()> change) {
    _app.Post(change);
    _app.PostEvent(Event::Custom);
}

void GoogleSync::run() {
    while (true) {
        optional<Request> request;
        {
            unique_lock<mutex> lock(_mutex);
            _changed.wait(lock, [this] { return _isStopped || _pending; });
            while (!_isStopped && _pending && !_pending->isManual &&
                   _changed.wait_for(lock, SETTLE_TIME) !=
                       cv_status::timeout) {
            }
            if (_isStopped)
                return;
            if (!_pending)
                continue;
            request = _pending;
            _pending = nullopt;
        }
        handle(*request);
    }
}

void GoogleSync::handle(const Request &request) {
    post([this] { _state.syncStatus = "syncing"; });

    vector<CalendarEvent> events = _events[request.month];
    GoogleResult result = _google.fetchMonth(request.month, request.calendars, events);
    if (result.status == GoogleStatus::NeedsSignIn && request.isManual) {
        _isSigningIn = true;
        result = _google.signIn([this] {
            post([this] { _state.syncStatus = "sign in with the browser"; });
        });
        _isSigningIn = false;
        if (result.status == GoogleStatus::Ok) {
            post([this] { _state.syncStatus = "syncing"; });
            result =
                _google.fetchMonth(request.month, request.calendars, events);
        }
    }
    if (_isStopped)
        return;

    // even after an error, since some of the calendars can have worked
    _events[request.month] = events;
    bool isSaved =
        result.status != GoogleStatus::Ok || saveEvents(_folder, _events);

    post([this, request, events, result, isSaved] {
        _state.syncStatus = "";
        _state.events[request.month] = events;
        if (result.status == GoogleStatus::Ok) {
            _loadedMonths.insert(request.month);
            if (!isSaved)
                _state.notification.show(NotificationType::Error,
                                         "Could not save the Google events");
            // a warning about the file is more important
            else if (request.isManual && _calendars.warning.empty())
                _state.notification.show(NotificationType::Success,
                                         "Google Calendar updated");
            return;
        }
        // without a setup, only say so when asked
        bool isQuiet = result.status == GoogleStatus::Cancelled ||
                       (result.status == GoogleStatus::NotSetUp &&
                        !request.isManual);
        if (!isQuiet)
            _state.notification.show(NotificationType::Error, result.message);
    });
}
