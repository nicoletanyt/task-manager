#include "google.hpp"
#include "process.hpp"
#include <algorithm>
#include <arpa/inet.h>
#include <chrono>
#include <cstdio>
#include <ctime>
#include <fcntl.h>
#include <fstream>
#include <netinet/in.h>
#include <nlohmann/json.hpp>
#include <poll.h>
#include <random>
#include <sstream>
#include <sys/socket.h>
#include <sys/stat.h>
#include <tuple>
#include <unistd.h>
using json = nlohmann::json;

// can be changed when building, to test without Google
#ifndef GOOGLE_AUTH_URL
#define GOOGLE_AUTH_URL "https://accounts.google.com/o/oauth2/v2/auth"
#endif
#ifndef GOOGLE_TOKEN_URL
#define GOOGLE_TOKEN_URL "https://oauth2.googleapis.com/token"
#endif
#ifndef GOOGLE_CALENDAR_URL
#define GOOGLE_CALENDAR_URL "https://www.googleapis.com/calendar/v3"
#endif

const string SCOPE = "https://www.googleapis.com/auth/calendar.events.readonly";
const chrono::minutes SIGN_IN_TIMEOUT(5);
// only to stop if the pages never end
const int MAX_PAGES = 50;

bool Month::operator==(const Month &other) const {
    return month == other.month && year == other.year;
}

bool Month::operator<(const Month &other) const {
    return tie(year, month) < tie(other.year, other.month);
}

static GoogleResult failed(const string &message) {
    return {GoogleStatus::Failed, message};
}

static string readFile(const string &path) {
    ifstream file(path);
    stringstream content;
    content << file.rdbuf();
    return content.str();
}

// Only the user can read the file. It is replaced in one step, so that it is
// never left half written.
static bool writePrivateFile(const string &path, const string &content) {
    string temporary = path + ".tmp";
    unlink(temporary.c_str());
    int file = open(temporary.c_str(),
                    O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, S_IRUSR | S_IWUSR);
    if (file == -1)
        return false;
    size_t written = 0;
    while (written < content.size()) {
        ssize_t count =
            write(file, content.data() + written, content.size() - written);
        if (count <= 0)
            break;
        written += count;
    }
    bool isWritten = close(file) == 0 && written == content.size();
    return isWritten && rename(temporary.c_str(), path.c_str()) == 0;
}

// an object without any values if it isn't valid
static json parseObject(const string &content) {
    json parsed = json::parse(content, nullptr, false);
    return parsed.is_object() ? parsed : json::object();
}

// empty if it is missing or something else
static string getString(const json &object, const string &key) {
    auto value = object.find(key);
    return value != object.end() && value->is_string() ? value->get<string>()
                                                       : "";
}

static json getObject(const json &object, const string &key) {
    auto value = object.find(key);
    return value != object.end() && value->is_object() ? *value
                                                       : json::object();
}

// Other people can write the text of an event. Control characters would break
// the layout, or could be commands for the terminal.
static string cleanText(const string &value) {
    string cleaned;
    for (size_t i = 0; i < value.size(); i++) {
        unsigned char c = value[i];
        unsigned char next = i + 1 < value.size() ? value[i + 1] : 0;
        if (c < 0x20 || c == 0x7f) {
            cleaned += ' ';
        } else if (c == 0xc2 && next >= 0x80 && next < 0xa0) {
            // the ones after ASCII take two bytes
            cleaned += ' ';
            i++;
        } else {
            cleaned += value[i];
        }
    }
    return cleaned;
}

static string encodeUrl(const string &value) {
    string encoded;
    for (unsigned char c : value) {
        if (c < 0x80 && (isalnum(c) || string("-._~").find(c) != string::npos)) {
            encoded += c;
        } else {
            char buffer[4];
            snprintf(buffer, sizeof(buffer), "%%%02X", c);
            encoded += buffer;
        }
    }
    return encoded;
}

static string decodeUrl(const string &value) {
    string decoded;
    for (size_t i = 0; i < value.size(); i++) {
        if (value[i] == '%' && i + 2 < value.size() &&
            isxdigit((unsigned char)value[i + 1]) &&
            isxdigit((unsigned char)value[i + 2])) {
            decoded += (char)stoi(value.substr(i + 1, 2), nullptr, 16);
            i += 2;
        } else {
            decoded += value[i] == '+' ? ' ' : value[i];
        }
    }
    return decoded;
}

static string encodeQuery(const vector<pair<string, string>> &parameters) {
    string query;
    for (const auto &[name, value] : parameters)
        query += (query.empty() ? "" : "&") + name + "=" + encodeUrl(value);
    return query;
}

static map<string, string> decodeQuery(const string &query) {
    map<string, string> parameters;
    stringstream stream(query);
    string parameter;
    while (getline(stream, parameter, '&')) {
        size_t equals = parameter.find('=');
        if (equals != string::npos)
            parameters[parameter.substr(0, equals)] =
                decodeUrl(parameter.substr(equals + 1));
    }
    return parameters;
}

// base64 for URLs, without padding
static string encodeBase64Url(const string &bytes) {
    static const string DIGITS = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                 "abcdefghijklmnopqrstuvwxyz0123456789-_";
    string encoded;
    unsigned int bits = 0;
    int count = 0;
    for (unsigned char byte : bytes) {
        bits = bits << 8 | byte;
        count += 8;
        while (count >= 6) {
            count -= 6;
            encoded += DIGITS[bits >> count & 63];
        }
    }
    if (count > 0)
        encoded += DIGITS[bits << (6 - count) & 63];
    return encoded;
}

static string randomString() {
    random_device device;
    string bytes;
    for (int i = 0; i < 32; i++)
        bytes += (char)(device() & 0xff);
    return encodeBase64Url(bytes);
}

// The IDs in calendars.txt, which was used before calendar.json. There is one
// per line. A # starts a comment, except inside of an ID, where some calendars
// have one.
static vector<string> loadCalendarIds(const string &folder) {
    ifstream file(folder + "/calendars.txt");
    vector<string> calendars;
    string line;
    while (getline(file, line)) {
        for (size_t i = 0; i < line.size(); i++) {
            if (line[i] == '#' && (i == 0 || isspace((unsigned char)line[i - 1])))
                line = line.substr(0, i);
        }
        size_t start = line.find_first_not_of(" \t\r");
        if (start == string::npos)
            continue;
        string calendar =
            line.substr(start, line.find_last_not_of(" \t\r") - start + 1);
        if (find(calendars.begin(), calendars.end(), calendar) ==
            calendars.end())
            calendars.push_back(calendar);
    }
    return calendars.empty() ? vector<string>{"primary"} : calendars;
}

// one calendar per line, with a different color for each, to fill in by hand
static string createCalendarFile(const vector<string> &ids) {
    // the last ones look the most like the sessions of tasks
    static const vector<string> COLOURS = {"blue", "green",  "orange", "red",
                                           "aqua", "yellow", "teal",   "ash",
                                           "pink", "violet"};
    string content;
    for (size_t i = 0; i < ids.size(); i++) {
        string id =
            json(ids[i]).dump(-1, ' ', false, json::error_handler_t::replace);
        content += string(i == 0 ? "" : ",\n") + "  { \"id\": " + id +
                   ", \"name\": \"\", \"colour\": \"" +
                   COLOURS[i % COLOURS.size()] + "\" }";
    }
    return "[\n" + content + "\n]\n";
}

CalendarList loadCalendars(const string &folder) {
    string path = folder + "/calendar.json";
    if (access(path.c_str(), F_OK) != 0) {
        if (access((folder + "/client.json").c_str(), F_OK) != 0)
            return {};
        if (!writePrivateFile(path,
                              createCalendarFile(loadCalendarIds(folder))))
            return {{}, false, "Could not create calendar.json"};
    }

    json items = json::parse(readFile(path), nullptr, false);
    if (!items.is_array())
        return {{}, false, "calendar.json is not a valid list of calendars"};

    CalendarList list;
    for (const json &item : items) {
        CalendarSource calendar;
        if (item.is_object()) {
            calendar.id = getString(item, "id");
            calendar.name = cleanText(getString(item, "name"));
            calendar.colour = getString(item, "colour");
            if (calendar.colour.empty())
                calendar.colour = getString(item, "color");
        }
        if (calendar.id.empty()) {
            list.warning = "A calendar in calendar.json has no id";
            continue;
        }
        bool isKnown =
            any_of(list.calendars.begin(), list.calendars.end(),
                   [&](const CalendarSource &other) {
                       return other.id == calendar.id;
                   });
        if (!isKnown)
            list.calendars.push_back(calendar);
    }
    return list;
}

GoogleResult GoogleCalendar::loadClient(Client &client) {
    string content = readFile(_folder + "/client.json");
    if (content.empty())
        return {GoogleStatus::NotSetUp, "data/google/client.json is missing"};
    json installed = getObject(parseObject(content), "installed");
    client = {getString(installed, "client_id"),
              getString(installed, "client_secret")};
    if (client.id.empty())
        return failed("client.json has to be for a Desktop app");
    return {GoogleStatus::Ok};
}

// quotes a value for the config of curl
static string quote(const string &value) {
    string quoted = "\"";
    for (char c : value) {
        if (c == '"' || c == '\\')
            quoted += '\\';
        // these would end the value. None of ours have them
        if (c != '\n' && c != '\r')
            quoted += c;
    }
    return quoted + "\"\n";
}

GoogleResult GoogleCalendar::request(const string &url, const string &form,
                                     const string &accessToken,
                                     Response &response) {
    // in the input, since the arguments are visible to other users
    string config = "url = " + quote(url);
    if (!form.empty())
        config += "data = " + quote(form);
    if (!accessToken.empty())
        config += "header = " + quote("Authorization: Bearer " + accessToken);

    optional<ProcessResult> result = runProcess(
        {"curl", "-q", "--silent", "--globoff", "--connect-timeout", "10",
         "--max-time", "30", "--write-out", "\n%{http_code}", "--config", "-"},
        config, _isCancelled);
    if (_isCancelled())
        return {GoogleStatus::Cancelled};
    if (!result || result->exitCode == 127)
        return failed("Google Calendar needs curl to be installed");
    size_t statusStart = result->output.rfind('\n');
    if (result->exitCode != 0 || statusStart == string::npos)
        return failed("Could not reach Google Calendar");

    response.status = atoi(result->output.c_str() + statusStart + 1);
    response.body = result->output.substr(0, statusStart);
    return {GoogleStatus::Ok};
}

GoogleResult GoogleCalendar::requestToken(const string &form,
                                          string &refreshToken) {
    Response response;
    GoogleResult result = request(GOOGLE_TOKEN_URL, form, "", response);
    if (result.status != GoogleStatus::Ok)
        return result;

    json body = parseObject(response.body);
    string error = getString(body, "error");
    if (error == "invalid_grant")
        return {GoogleStatus::NeedsSignIn,
                "Google sign-in has expired. Press r to sign in"};
    if (error == "invalid_client" || error == "unauthorized_client")
        return failed("Google doesn't accept client.json");
    string token = getString(body, "access_token");
    if (response.status != 200 || token.empty())
        return failed("Google sign-in failed (" + to_string(response.status) +
                      ")");

    auto expiresIn = body.find("expires_in");
    int seconds = expiresIn != body.end() && expiresIn->is_number_integer()
                      ? expiresIn->get<int>()
                      : 0;
    _accessToken = token;
    // a bit early, so that it doesn't expire on the way
    _accessTokenExpiry = time(nullptr) + seconds - 60;
    refreshToken = getString(body, "refresh_token");
    return {GoogleStatus::Ok};
}

GoogleResult GoogleCalendar::refreshAccess() {
    Client client;
    GoogleResult result = loadClient(client);
    if (result.status != GoogleStatus::Ok)
        return result;
    if (!_accessToken.empty() && time(nullptr) < _accessTokenExpiry)
        return {GoogleStatus::Ok};

    string saved = getString(parseObject(readFile(_folder + "/token.json")),
                             "refresh_token");
    if (saved.empty())
        return {GoogleStatus::NeedsSignIn,
                "Press r to sign in to Google Calendar"};
    string unused;
    return requestToken(encodeQuery({{"client_id", client.id},
                                     {"client_secret", client.secret},
                                     {"grant_type", "refresh_token"},
                                     {"refresh_token", saved}}),
                        unused);
}

// listens on a free port that only this computer can reach. Returns -1 if it
// fails
static int startListening(int &port) {
    int listener = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    socklen_t length = sizeof(address);
    if (listener != -1 &&
        (bind(listener, (sockaddr *)&address, length) != 0 ||
         listen(listener, 8) != 0 ||
         getsockname(listener, (sockaddr *)&address, &length) != 0)) {
        close(listener);
        return -1;
    }
    port = ntohs(address.sin_port);
    return listener;
}

// the parameters of a request from the browser, or none for any other request
static map<string, string> readRedirect(int connection) {
    // a browser can open a connection without using it
    timeval timeout = {1, 0};
    setsockopt(connection, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    string request;
    char buffer[4096];
    while (request.find("\r\n") == string::npos && request.size() < 16384) {
        ssize_t count = read(connection, buffer, sizeof(buffer));
        if (count <= 0)
            return {};
        request.append(buffer, count);
    }
    // GET /?code=...&state=... HTTP/1.1
    const string START = "GET /?";
    size_t end = request.find(' ', START.size());
    if (request.rfind(START, 0) != 0 || end == string::npos)
        return {};
    return decodeQuery(request.substr(START.size(), end - START.size()));
}

static void sendPage(int connection, const string &status,
                     const string &message) {
    string body = "<!doctype html><meta charset=utf-8><title>Calendar</title>"
                  "<p style=\"font-family:sans-serif;margin:3em\">" +
                  message;
    string page = "HTTP/1.1 " + status +
                  "\r\nContent-Type: text/html; charset=utf-8"
                  "\r\nContent-Length: " +
                  to_string(body.size()) + "\r\nConnection: close\r\n\r\n" +
                  body;
    send(connection, page.data(), page.size(), MSG_NOSIGNAL);
}

GoogleResult GoogleCalendar::signIn(const function<void()> &onWaiting) {
    Client client;
    GoogleResult result = loadClient(client);
    if (result.status != GoogleStatus::Ok)
        return result;

    // proves that the answer is for this request, and that the code is used by
    // the app that asked for it
    string state = randomString(), verifier = randomString();
    optional<ProcessResult> hash = runProcess(
        {"openssl", "dgst", "-sha256", "-binary"}, verifier, _isCancelled);
    if (_isCancelled())
        return {GoogleStatus::Cancelled};
    if (!hash || hash->output.size() != 32)
        return failed("Signing in needs openssl to be installed");

    int port = 0;
    int listener = startListening(port);
    if (listener == -1)
        return failed("Could not wait for the answer from the browser");
    string redirect = "http://127.0.0.1:" + to_string(port);

    string url = string(GOOGLE_AUTH_URL) + "?" +
                 encodeQuery({{"client_id", client.id},
                              {"redirect_uri", redirect},
                              {"response_type", "code"},
                              {"scope", SCOPE},
                              {"state", state},
                              {"code_challenge", encodeBase64Url(hash->output)},
                              {"code_challenge_method", "S256"},
                              {"access_type", "offline"},
                              {"prompt", "consent"}});
    if (!openInBrowser(url)) {
        close(listener);
        return failed("Could not open the browser");
    }
    onWaiting();

    string code;
    result = failed("Google sign-in took too long. Press r to try again");
    auto deadline = chrono::steady_clock::now() + SIGN_IN_TIMEOUT;
    while (chrono::steady_clock::now() < deadline) {
        if (_isCancelled()) {
            result = {GoogleStatus::Cancelled};
            break;
        }
        pollfd readable = {listener, POLLIN, 0};
        if (poll(&readable, 1, 50) <= 0)
            continue;
        int connection = accept4(listener, nullptr, nullptr, SOCK_CLOEXEC);
        if (connection == -1)
            continue;

        map<string, string> answer = readRedirect(connection);
        bool isDone = false;
        if (answer["state"] != state) {
            // something else, such as a request for an icon
            sendPage(connection, "404 Not Found", "Not found.");
        } else if (answer["code"].empty()) {
            sendPage(connection, "200 OK", "Access was not given.");
            result = failed("Google Calendar access was not given");
            isDone = true;
        } else {
            sendPage(connection, "200 OK",
                     "Signed in. You can close this and go back to the app.");
            code = answer["code"];
            isDone = true;
        }
        close(connection);
        if (isDone)
            break;
    }
    close(listener);
    if (code.empty())
        return result;

    string refreshToken;
    result = requestToken(encodeQuery({{"client_id", client.id},
                                       {"client_secret", client.secret},
                                       {"code", code},
                                       {"code_verifier", verifier},
                                       {"grant_type", "authorization_code"},
                                       {"redirect_uri", redirect}}),
                          refreshToken);
    if (result.status == GoogleStatus::NeedsSignIn)
        return failed("Google sign-in failed. Press r to try again");
    if (result.status != GoogleStatus::Ok)
        return result;
    if (refreshToken.empty() ||
        !writePrivateFile(_folder + "/token.json",
                          json({{"refresh_token", refreshToken}}).dump()))
        return failed("Could not save the Google sign-in");
    return result;
}

// the start of a month here, as a time that Google understands
static string formatMonthStart(const Month &month) {
    tm start = {};
    start.tm_mday = 1;
    start.tm_mon = month.month - 1;
    start.tm_year = month.year - 1900;
    start.tm_isdst = -1;
    time_t time = mktime(&start);
    tm utc = {};
    gmtime_r(&time, &utc);
    char buffer[30];
    strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &utc);
    return buffer;
}

// YYYY-MM-DDTHH:MM:SS, then an optional fraction, and Z or +HH:MM
static optional<tm> parseEventTime(const string &value) {
    tm time = {};
    int length = 0;
    if (sscanf(value.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d%n", &time.tm_year,
               &time.tm_mon, &time.tm_mday, &time.tm_hour, &time.tm_min,
               &time.tm_sec, &length) != 6)
        return nullopt;
    time.tm_year -= 1900;
    time.tm_mon--;
    time_t seconds = timegm(&time);

    size_t zone = value.find_first_of("Z+-", length);
    if (zone == string::npos)
        return nullopt;
    if (value[zone] != 'Z') {
        int hours = 0, minutes = 0;
        if (sscanf(value.c_str() + zone + 1, "%2d:%2d", &hours, &minutes) != 2)
            return nullopt;
        int offset = (hours * 60 + minutes) * 60;
        seconds -= value[zone] == '-' ? -offset : offset;
    }
    tm local = {};
    localtime_r(&seconds, &local);
    return local;
}

static bool isDeclined(const json &event) {
    auto attendees = event.find("attendees");
    if (attendees == event.end() || !attendees->is_array())
        return false;
    return any_of(attendees->begin(), attendees->end(), [](const json &person) {
        return person.is_object() && person.value("self", json()) == true &&
               getString(person, "responseStatus") == "declined";
    });
}

// adds the days of an event that are in the month. All-day events don't have
// any times, so they are left out
static void addEvent(const json &event, const string &calendar,
                     const Month &month, vector<CalendarEvent> &events) {
    if (!event.is_object() || getString(event, "status") == "cancelled" ||
        getString(event, "eventType") == "workingLocation" || isDeclined(event))
        return;
    optional<tm> start =
        parseEventTime(getString(getObject(event, "start"), "dateTime"));
    optional<tm> end =
        parseEventTime(getString(getObject(event, "end"), "dateTime"));
    if (!start || !end)
        return;

    string title = cleanText(getString(event, "summary"));
    CalendarEvent part = {
        .id = getString(event, "iCalUID"),
        .calendar = calendar,
        .title = title.empty() ? "(No title)" : title,
        .location = cleanText(getString(event, "location")),
        .link = getString(event, "htmlLink"),
    };
    Date firstDay = toDate(*start), lastDay = toDate(*end);
    int startMinute = start->tm_hour * 60 + start->tm_min;
    int endMinute = end->tm_hour * 60 + end->tm_min;

    // skip the days before the month, since an event can be very long
    Date day = max(firstDay, Date{1, month.month, month.year});
    for (; !(lastDay < day) && day.month == month.month &&
           day.year == month.year;
         day = nextDay(day)) {
        part.date = day;
        part.time.start = day == firstDay ? startMinute : 0;
        part.time.end = day == lastDay ? endMinute : MINUTES_IN_DAY;
        // one that ends at midnight has nothing on its last day
        if (part.time.end == 0 && !(day == firstDay))
            continue;
        // can end before it starts when the clocks change
        part.time.end = max(part.time.end, part.time.start);
        events.push_back(part);
    }
}

GoogleResult GoogleCalendar::fetchCalendar(const CalendarSource &calendar,
                                           const Month &month,
                                           vector<CalendarEvent> &events) {
    Month next = month.month == 12 ? Month{1, month.year + 1}
                                   : Month{month.month + 1, month.year};
    string page;
    bool hasRetried = false;
    for (int i = 0; i < MAX_PAGES; i++) {
        vector<pair<string, string>> parameters = {
            {"timeMin", formatMonthStart(month)},
            {"timeMax", formatMonthStart(next)},
            // repeating events as separate ones
            {"singleEvents", "true"},
            {"maxResults", "2500"},
            {"fields", "nextPageToken,items(iCalUID,status,summary,location,"
                       "htmlLink,eventType,start,end,"
                       "attendees(self,responseStatus))"}};
        if (!page.empty())
            parameters.push_back({"pageToken", page});

        Response response;
        GoogleResult result =
            request(string(GOOGLE_CALENDAR_URL) + "/calendars/" +
                        encodeUrl(calendar.id) + "/events?" +
                        encodeQuery(parameters),
                    "", _accessToken, response);
        if (result.status != GoogleStatus::Ok)
            return result;

        json body = parseObject(response.body);
        if (response.status == 401) {
            // it can stop working before it expires
            _accessToken = "";
            if (hasRetried)
                return {GoogleStatus::NeedsSignIn,
                        "Google sign-in has expired. Press r to sign in"};
            hasRetried = true;
            result = refreshAccess();
            if (result.status != GoogleStatus::Ok)
                return result;
            continue;
        }
        if (response.status == 404)
            return failed("Calendar not found: " + cleanText(calendar.label()));
        if (response.status == 403 &&
            response.body.find("accessNotConfigured") != string::npos)
            return failed("Enable the Google Calendar API in your project");
        if (response.status != 200)
            return failed("Google Calendar returned an error (" +
                          to_string(response.status) + ")");

        auto items = body.find("items");
        if (items != body.end() && items->is_array()) {
            for (const json &event : *items)
                addEvent(event, calendar.id, month, events);
        }
        page = getString(body, "nextPageToken");
        if (page.empty())
            return {GoogleStatus::Ok};
    }
    return failed("Google Calendar has too many events");
}

GoogleResult GoogleCalendar::fetchMonth(const Month &month,
                                        const vector<CalendarSource> &calendars,
                                        vector<CalendarEvent> &events) {
    GoogleResult result = refreshAccess();
    if (result.status != GoogleStatus::Ok)
        return result;

    vector<CalendarEvent> updated;
    for (const CalendarSource &calendar : calendars) {
        vector<CalendarEvent> found;
        GoogleResult calendarResult = fetchCalendar(calendar, month, found);
        if (calendarResult.status == GoogleStatus::Cancelled ||
            calendarResult.status == GoogleStatus::NeedsSignIn)
            return calendarResult;
        if (calendarResult.status != GoogleStatus::Ok) {
            // the other calendars can still work
            result = calendarResult;
            found.clear();
            copy_if(events.begin(), events.end(), back_inserter(found),
                    [&](const CalendarEvent &event) {
                        return event.calendar == calendar.id;
                    });
        }
        for (const CalendarEvent &event : found) {
            // the same meeting can be in more than one calendar
            bool isKnown = any_of(
                updated.begin(), updated.end(), [&](const CalendarEvent &other) {
                    return !event.id.empty() && other.id == event.id &&
                           other.date == event.date && other.time == event.time;
                });
            if (!isKnown)
                updated.push_back(event);
        }
    }
    events = updated;
    return result;
}

EventsByMonth loadEvents(const string &folder, const CalendarList &list) {
    EventsByMonth events;
    json saved = parseObject(readFile(folder + "/events.json"));
    auto items = saved.find("events");
    if (items == saved.end() || !items->is_array())
        return events;
    for (const json &item : *items) {
        if (!item.is_object())
            continue;
        optional<Date> date = parseDate(getString(item, "date"));
        optional<TimeRange> time = parseTimeRange(getString(item, "time"));
        string calendar = getString(item, "calendar");
        // keep all of them when it isn't known which calendars are chosen
        bool isChosen =
            !list.isValid ||
            any_of(list.calendars.begin(), list.calendars.end(),
                   [&](const CalendarSource &other) {
                       return other.id == calendar;
                   });
        if (!date || !time || !isChosen)
            continue;
        events[{date->month, date->year}].push_back(
            {getString(item, "id"), calendar, getString(item, "title"),
             getString(item, "location"), getString(item, "link"), *date,
             *time});
    }
    return events;
}

bool saveEvents(const string &folder, const EventsByMonth &events) {
    json items = json::array();
    for (const auto &[month, monthEvents] : events) {
        for (const CalendarEvent &event : monthEvents)
            items.push_back({{"id", event.id},
                             {"calendar", event.calendar},
                             {"title", event.title},
                             {"location", event.location},
                             {"link", event.link},
                             {"date", formatDate(event.date)},
                             {"time", formatTimeRange(event.time)}});
    }
    return writePrivateFile(
        folder + "/events.json",
        json({{"events", items}})
            .dump(1, ' ', false, json::error_handler_t::replace));
}
