#include "file.hpp"
#include "taskfile.hpp"
#include <filesystem>
#include <iostream>
#include <sys/stat.h>
#include <unistd.h>
using namespace std;

static int failures = 0;

template <typename T>
static void check(const string &name, const T &actual, const T &expected) {
    if (actual == expected)
        return;
    failures++;
    cout << "FAILED " << name << "\n  expected: " << expected
         << "\n  actual:   " << actual << "\n";
}

// what is in the file after loading and saving it
static string resaveTodos(const string &content) {
    return formatTodos(parseTodos(content));
}

static string resaveDump(const string &content) {
    return formatDump(parseDump(content));
}

static void testTodoFile() {
    const string FULL = "[ ] plain\n"
                        "[~] doing\n"
                        "\t> a note\n"
                        "\t@priority\n"
                        "\t@assigned 01/02/2027, 02/02/2027 09:00-10:30\n"
                        "\t@target 03/02/2027\n"
                        "\t@due 04/02/2027\n"
                        "\t[x] sub\n"
                        "\t\t@priority\n"
                        "\t\t[ ] sub of sub\n"
                        "\t\t\t> deep note\n"
                        "\t[ ] second sub\n"
                        "[x] done\n"
                        "\t@priority\n";
    check("everything stays the same", resaveTodos(FULL), FULL);
    check<string>("empty file", resaveTodos(""), "");

    vector<Todo> todos = parseTodos(FULL);
    check<size_t>("top level", todos.size(), 3);
    check("priority", todos[1].isPriority, true);
    check("no priority", todos[0].isPriority, false);
    check<string>("note", todos[1].statusNote, "a note");
    check<size_t>("sessions", todos[1].sessions.size(), 2);
    check<string>("nesting", todos[1].subtasks[0].subtasks[0].title,
                  "sub of sub");

    // titles that look like something else in the file
    for (string title : {"> quote", "@priority", "@due 01/01/2027", "[x] box",
                         "  spaces  ", "héllo ✓"}) {
        string content = "[ ] first\n[ ] " + title + "\n";
        check("title " + title, resaveTodos(content), content);
        check<string>("title of " + title, parseTodos(content)[1].title, title);
    }
}

static void testEditedTodoFile() {
    check<string>("without checkboxes", resaveTodos("one\n\n\ttwo\n   \n"),
                  "[ ] one\n\t[ ] two\n");
    check<string>("Windows line endings",
                  resaveTodos("[ ] a\r\n\t> note\r\n\t@priority\r\n"
                              "\t@due 01/02/2027\r\n\r\n"),
                  "[ ] a\n\t> note\n\t@priority\n\t@due 01/02/2027\n");
    check<string>("space after priority", resaveTodos("[ ] a\n\t@priority \n"),
                  "[ ] a\n\t@priority\n");
    check<string>("a nesting level that is too deep",
                  resaveTodos("[ ] a\n\t\t\t[ ] b\n"), "[ ] a\n\t[ ] b\n");

    // the details after a date that isn't valid stay with their todo
    for (string invalid : {"@assigned soon", "@due 31/02/2027", "@target",
                           "@due 01/02/2027 09:00-10:00"}) {
        vector<Todo> todos = parseTodos(
            "[ ] a\n\t" + invalid +
            "\n\t@priority\n\t@due 04/02/2027\n\t> note\n\t[ ] sub\n[ ] b\n");
        check<size_t>("todos after " + invalid, todos.size(), 2);
        check("priority after " + invalid, todos[0].isPriority, true);
        check("due after " + invalid, todos[0].dueDate.has_value(), true);
        check<string>("note after " + invalid, todos[0].statusNote, "note");
        check<size_t>("subtasks after " + invalid, todos[0].subtasks.size(), 2);
        check<string>("kept " + invalid, todos[0].subtasks[0].title, invalid);
    }
}

static void testDumpFile() {
    const string FULL = "[ ] a\n[x] b\n\t@priority\n[ ] [~] c\n";
    check("dump stays the same", resaveDump(FULL), FULL);
    check<string>("edited dump",
                  resaveDump("a\r\n@priority \r\n\r\n[x] b\r\n[~] c\r\n"),
                  "[ ] a\n\t@priority\n[x] b\n[ ] [~] c\n");
    const string NESTED = "[ ] a\n\t@priority\n\t[x] b\n\t\t@priority\n"
                          "\t\t[ ] c\n\t[ ] d\n[ ] e\n";
    check("nested dump", resaveDump(NESTED), NESTED);
}

static void testTree() {
    vector<Todo> todos =
        parseTodos("[x] a\n\t[ ] b\n\t\t[x] c\n[ ] d\n");
    int done = 0, total = 0;
    countTodos(todos, done, total);
    check("done", done, 2);
    check("total", total, 4);

    vector<int> path;
    const Todo *target = &todos[0].subtasks[0].subtasks[0];
    check("found", findPath(todos, target, path), true);
    check("path", path == vector<int>{0, 0, 0}, true);

    check<size_t>("folded rows", getVisibleRows(todos, 1).size(), 2);
    todos[0].opened = true;
    check<size_t>("unfolded rows", getVisibleRows(todos, 1).size(), 3);

    check("removed", removeTodo(todos, &todos[0].subtasks[0]), true);
    check<string>("after removing", formatTodos(todos), "[x] a\n[ ] d\n");
}

static void testMoving() {
    const string DETAILS = "\t> note\n\t@priority\n\t@due 04/02/2027\n";
    vector<Todo> todos =
        parseTodos("[ ] a\n\t[ ] b\n[~] c\n" + DETAILS + "\t[x] d\n[ ] e\n");

    check("first", moveUnder(todos, &todos[0], &todos[0]) == nullptr, true);
    check("under its own subtask",
          moveUnder(todos, &todos[1], &todos[1].subtasks[0]) == nullptr, true);
    check("under its parent",
          moveUnder(todos, &todos[0].subtasks[0], &todos[0]) == nullptr, true);
    check("out of the top level", moveOut(todos, &todos[1]) == nullptr, true);
    const string BEFORE = formatTodos(todos);

    Todo *moved = moveUnder(todos, &todos[1], &todos[0].subtasks[0]);
    check<string>("moved todo", moved ? moved->title : "none", "c");
    check<string>("two levels deep", formatTodos(todos),
                  "[ ] a\n\t[ ] b\n\t\t[~] c\n\t\t\t> note\n"
                  "\t\t\t@priority\n\t\t\t@due 04/02/2027\n"
                  "\t\t\t[x] d\n[ ] e\n");
    moved = moveOut(todos, moved);
    check("next to its parent", moved == &todos[0].subtasks[1], true);
    moved = moveOut(todos, moved);
    check("at the top level", moved == &todos[1], true);
    check("back where it was", formatTodos(todos), BEFORE);

    vector<DumpItem> items = parseDump("a\n[x] b\n\t@priority\nc\n");
    moveUnder(items, &items[1], &items[0]);
    check<string>("dump", formatDump(items),
                  "[ ] a\n\t[x] b\n\t\t@priority\n[ ] c\n");
}

static void testToday() {
    const Date TODAY = {25, 12, 2026};
    vector<Todo> todos = parseTodos(
        "[ ] due\n\t@due 25/12/2026\n"
        "[ ] late\n\t@assigned 25/12/2026 14:00-15:00, 26/12/2026 08:00-09:00\n"
        "[ ] overdue\n\t@due 24/12/2026\n"
        "[ ] parent\n"
        "\t[x] done\n\t\t@due 25/12/2026\n"
        "\t\t[~] early\n\t\t\t@due 25/12/2026\n"
        "\t\t\t@assigned 25/12/2026 09:00-10:00, 25/12/2026 16:00-17:00\n"
        "[ ] all\n\t@assigned 25/12/2026\n\t@target 25/12/2026\n"
        "\t@due 25/12/2026\n"
        "[ ] target\n\t@target 25/12/2026\n"
        "[ ] tomorrow\n\t@assigned 26/12/2026\n"
        "[ ] no date\n");
    string rows;
    for (const TodayRow &row : getTodayRows(todos, TODAY)) {
        rows += row.todo->title + "<" + (row.parent ? row.parent->title : "");
        for (const TimeRange &time : row.times)
            rows += " " + formatTimeRange(time);
        rows += "\n";
    }
    check<string>("today", rows,
                  "early<done 09:00-10:00 16:00-17:00\n"
                  "late< 14:00-15:00\ndue<\nall<\ntarget<\n");
}

static void testDates() {
    const Date TODAY = {25, 12, 2026}; // a Friday
    auto parse = [&](const string &input) {
        optional<Date> date = parseDateInput(input, TODAY);
        return date ? formatDate(*date) : "none";
    };
    check<string>("full", parse("01/02/2027"), "01/02/2027");
    check<string>("next year", parse("24/12"), "24/12/2027");
    check<string>("today", parse("25/12"), "25/12/2026");
    check<string>("weekday", parse("mon"), "28/12/2026");
    check<string>("same weekday", parse("friday"), "25/12/2026");
    check<string>("leap day", parse("29/02"), "29/02/2028");
    check<string>("no such day", parse("31/02"), "none");
    check<string>("not a date", parse("soon"), "none");
    check<string>("shorter month", formatDate(addMonths({31, 1, 2027}, 1)),
                  "28/02/2027");
    check<string>("day before", formatDate(previousDay({1, 1, 2027})),
                  "31/12/2026");

    auto range = [](const string &input) {
        optional<TimeRange> time = parseTimeRange(input);
        return time ? formatTimeRange(*time) : "none";
    };
    check<string>("hours", range("9-10"), "09:00-10:00");
    check<string>("midnight", range("23:30-24:00"), "23:30-24:00");
    check<string>("too late", range("23:00-24:30"), "none");

    Todo todo = {.title = "a", .dueDate = Date{24, 12, 2026}};
    check("overdue", isOverdue(todo, DateField::Due, TODAY), true);
    todo.status = TaskStatus::Done;
    check("done in time", isOverdue(todo, DateField::Due, TODAY), false);
}

static void testFiles() {
    string folder = (filesystem::temp_directory_path() / "calendar-XXXXXX");
    if (mkdtemp(folder.data()) == nullptr) {
        check("temporary folder", false, true);
        return;
    }
    string path = folder + "/file.txt";
    check<string>("missing file", loadFile(path).value_or("failed"), "");
    check("a folder can't be read", loadFile(folder).has_value(), false);
    check("written", writeFileAtomically(path, "one\n"), true);
    chmod(path.c_str(), 0640);
    check("replaced", writeFileAtomically(path, "two\n"), true);
    check<string>("content", loadFile(path).value_or("failed"), "two\n");
    struct stat info = {};
    stat(path.c_str(), &info);
    check<int>("permissions", info.st_mode & 0777, 0640);
    check("no folder", writeFileAtomically(folder + "/x/file.txt", "a"), false);
    filesystem::remove_all(folder);
}

int main() {
    testTodoFile();
    testEditedTodoFile();
    testDumpFile();
    testTree();
    testMoving();
    testToday();
    testDates();
    testFiles();
    if (failures == 0)
        cout << "All tests passed\n";
    return failures == 0 ? 0 : 1;
}
