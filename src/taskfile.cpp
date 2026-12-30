#include "taskfile.hpp"
#include <sstream>
using namespace std;

static const TaskStatus ALL_STATUSES[] = {TaskStatus::Todo, TaskStatus::Doing,
                                          TaskStatus::Done};

// checkbox before the title
static string statusPrefix(TaskStatus status) {
    switch (status) {
    case TaskStatus::Doing:
        return "[~] ";
    case TaskStatus::Done:
        return "[x] ";
    default:
        return "[ ] ";
    }
}

static const string PRIORITY_LINE = "@priority";

// shown before the dates of a field
static string datePrefix(DateField field) {
    return "@" + dateFieldLabel(field) + " ";
}

static bool startsWith(const string &line, const string &prefix) {
    return line.rfind(prefix, 0) == 0;
}

// the lines that aren't blank, which can also end the way they do on Windows
static vector<string> splitLines(const string &content) {
    vector<string> lines;
    stringstream stream(content);
    string line;
    while (getline(stream, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (!isBlank(line))
            lines.push_back(line);
    }
    return lines;
}

// the spaces around it are easy to change by accident, so they don't matter
static bool isPriorityLine(const string &line) {
    size_t start = line.find_first_not_of(" \t");
    return start != string::npos &&
           line.substr(start, line.find_last_not_of(" \t") - start + 1) ==
               PRIORITY_LINE;
}

// Takes the checkbox off the title. Lines without one are plain titles that are
// still to do.
static TaskStatus readCheckbox(string &title) {
    for (TaskStatus status : ALL_STATUSES) {
        string prefix = statusPrefix(status);
        if (startsWith(title, prefix)) {
            title = title.substr(prefix.size());
            return status;
        }
    }
    return TaskStatus::Todo;
}

// adds it after the others, and returns where it is
template <typename T>
static T &addAtDepth(vector<T> &items, const T &item, size_t depth) {
    // walk down the last item of each level to find the parent
    vector<T> *siblings = &items;
    for (size_t i = 0; i < depth && !siblings->empty(); i++)
        siblings = &siblings->back().subtasks;
    siblings->push_back(item);
    return siblings->back();
}

enum class DateLine { None, Valid, Invalid };

// reads a line of dates into the todo, if it is one
static DateLine readDates(Todo &todo, const string &line) {
    for (DateField field : ALL_DATE_FIELDS) {
        string prefix = datePrefix(field);
        // the space at the end is gone when there are no dates
        if (!startsWith(line + " ", prefix))
            continue;

        string error;
        optional<vector<Session>> sessions =
            parseSessions((line + " ").substr(prefix.size()), parseDate,
                          nullopt, error);
        bool isValid = sessions && !sessions->empty() &&
                       setSessions(todo, field, *sessions);
        return isValid ? DateLine::Valid : DateLine::Invalid;
    }
    return DateLine::None;
}

static void writeTodos(string &out, const vector<Todo> &todos, int depth) {
    string indentation(depth, '\t');
    for (const Todo &todo : todos) {
        out += indentation + statusPrefix(todo.status) + todo.title + "\n";
        if (!todo.statusNote.empty())
            out += indentation + "\t> " + todo.statusNote + "\n";
        if (todo.isPriority)
            out += indentation + "\t" + PRIORITY_LINE + "\n";
        for (DateField field : ALL_DATE_FIELDS) {
            vector<Session> sessions = getSessions(todo, field);
            if (!sessions.empty())
                out += indentation + "\t" + datePrefix(field) +
                       joinSessions(sessions) + "\n";
        }
        writeTodos(out, todo.subtasks, depth + 1);
    }
}

string formatTodos(const vector<Todo> &todos) {
    string content;
    writeTodos(content, todos, 0);
    return content;
}

vector<Todo> parseTodos(const string &content) {
    vector<Todo> todos;
    // the one that the details below it are for
    Todo *last = nullptr;
    for (string line : splitLines(content)) {
        size_t depth = line.find_first_not_of('\t');
        line = line.substr(depth);

        if (last != nullptr) {
            if (startsWith(line, "> ")) {
                last->statusNote = line.substr(2);
                continue;
            }
            if (isPriorityLine(line)) {
                last->isPriority = true;
                continue;
            }
            DateLine dates = readDates(*last, line);
            if (dates == DateLine::Valid)
                continue;
            if (dates == DateLine::Invalid) {
                // A subtask, so that it is visible and doesn't get lost on the
                // next save. The details after it are still for the same todo.
                last->subtasks.push_back({.title = line});
                continue;
            }
        }

        Todo todo = {.title = line};
        todo.status = readCheckbox(todo.title);

        last = &addAtDepth(todos, todo, depth);
    }
    return todos;
}

static void writeDump(string &out, const vector<DumpItem> &items, int depth) {
    string indentation(depth, '\t');
    for (const DumpItem &item : items) {
        out += indentation +
               statusPrefix(item.isDone ? TaskStatus::Done : TaskStatus::Todo) +
               item.title + "\n";
        if (item.isPriority)
            out += indentation + "\t" + PRIORITY_LINE + "\n";
        writeDump(out, item.subtasks, depth + 1);
    }
}

string formatDump(const vector<DumpItem> &items) {
    string content;
    writeDump(content, items, 0);
    return content;
}

vector<DumpItem> parseDump(const string &content) {
    vector<DumpItem> items;
    // the one that a priority line below it is for
    DumpItem *last = nullptr;
    for (string line : splitLines(content)) {
        if (last != nullptr && isPriorityLine(line)) {
            last->isPriority = true;
            continue;
        }
        size_t depth = line.find_first_not_of('\t');
        line = line.substr(depth);

        DumpItem item = {.title = line};
        TaskStatus status = readCheckbox(item.title);
        // there is no such status here, so it is a part of the title
        if (status == TaskStatus::Doing)
            item.title = line;
        item.isDone = status == TaskStatus::Done;
        last = &addAtDepth(items, item, depth);
    }
    return items;
}
