#include "todo.hpp"
#include <algorithm>
using namespace std;

bool isBlank(const string &value) {
    return value.find_first_not_of(" \t\r") == string::npos;
}

TaskStatus nextStatus(TaskStatus status) {
    switch (status) {
    case TaskStatus::Todo:
        return TaskStatus::Doing;
    case TaskStatus::Doing:
        return TaskStatus::Done;
    default:
        return TaskStatus::Todo;
    }
}

string dateFieldLabel(DateField field) {
    switch (field) {
    case DateField::Assigned:
        return "assigned";
    case DateField::Target:
        return "target";
    default:
        return "due";
    }
}

bool isOverdue(const Todo &todo, DateField field, const Date &today) {
    return field == DateField::Due && todo.dueDate && *todo.dueDate < today &&
           todo.status != TaskStatus::Done;
}

vector<Session> getSessions(const Todo &todo, DateField field) {
    if (field == DateField::Assigned)
        return todo.sessions;
    const optional<Date> &date =
        field == DateField::Target ? todo.targetDate : todo.dueDate;
    return date ? vector<Session>{{*date}} : vector<Session>{};
}

vector<Date> getDates(const Todo &todo, DateField field) {
    vector<Date> dates;
    for (const Session &session : getSessions(todo, field))
        dates.push_back(session.date);
    // the sessions are in order already
    dates.erase(unique(dates.begin(), dates.end()), dates.end());
    return dates;
}

bool isOnDay(const Todo &todo, DateField field, const Date &day) {
    vector<Date> dates = getDates(todo, field);
    return find(dates.begin(), dates.end(), day) != dates.end();
}

bool setSessions(Todo &todo, DateField field, vector<Session> sessions) {
    sort(sessions.begin(), sessions.end());
    sessions.erase(unique(sessions.begin(), sessions.end()), sessions.end());

    if (field == DateField::Assigned) {
        todo.sessions = sessions;
        return true;
    }
    if (sessions.size() > 1 || (!sessions.empty() && sessions[0].time))
        return false;
    optional<Date> &date =
        field == DateField::Target ? todo.targetDate : todo.dueDate;
    date = sessions.empty() ? nullopt : optional<Date>(sessions[0].date);
    return true;
}

void countTodos(const vector<Todo> &todos, int &done, int &total) {
    for (const Todo &todo : todos) {
        total++;
        if (todo.status == TaskStatus::Done)
            done++;
        countTodos(todo.subtasks, done, total);
    }
}

vector<Row> getVisibleRows(vector<Todo> &todos, int depth) {
    vector<Row> rows;
    for (Todo &todo : todos) {
        rows.push_back({&todo, depth});
        if (todo.opened && todo.subtasks.size() > 0) {
            vector<Row> sub = getVisibleRows(todo.subtasks, depth + 1);
            rows.insert(rows.end(), sub.begin(), sub.end());
        }
    }
    return rows;
}

static void collectTodayRows(vector<Todo> &todos, const Todo *parent,
                             const Date &today, vector<TodayRow> &rows) {
    for (Todo &todo : todos) {
        bool isToday = any_of(
            begin(ALL_DATE_FIELDS), end(ALL_DATE_FIELDS),
            [&](DateField field) { return isOnDay(todo, field, today); });
        if (isToday && todo.status != TaskStatus::Done) {
            TodayRow row = {&todo, parent, {}};
            for (const Session &session : todo.sessions) {
                if (session.date == today && session.time)
                    row.times.push_back(*session.time);
            }
            rows.push_back(row);
        }
        collectTodayRows(todo.subtasks, &todo, today, rows);
    }
}

vector<TodayRow> getTodayRows(vector<Todo> &todos, const Date &today) {
    vector<TodayRow> rows;
    collectTodayRows(todos, nullptr, today, rows);
    // the others stay in the order of the tasks
    stable_sort(rows.begin(), rows.end(),
                [](const TodayRow &a, const TodayRow &b) {
                    if (a.times.empty() || b.times.empty())
                        return !a.times.empty() && b.times.empty();
                    return a.times[0].start < b.times[0].start;
                });
    return rows;
}
