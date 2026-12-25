#pragma once

#include "todo.hpp"
#include <string>
#include <vector>
using namespace std;

// The text of todo.txt. There is one line per todo, with a leading tab for each
// level of nesting. Its details are on their own lines below, one level deeper:
// a status note that starts with "> ", "@priority", and a line for each kind of
// date that is set, such as "@due 30/12/2026".
string formatTodos(const vector<Todo> &todos);
vector<Todo> parseTodos(const string &content);

// The text of dump.txt, which is the same without the nesting, notes and dates.
string formatDump(const vector<DumpItem> &items);
vector<DumpItem> parseDump(const string &content);
