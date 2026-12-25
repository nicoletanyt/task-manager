#pragma once

#include "todo.hpp"
#include <string>
#include <vector>

// The text of todo.txt. There is one line per todo, with a leading tab for each
// level of nesting. Its details are on their own lines below, one level deeper:
// a status note that starts with "> ", "@priority", and a line for each kind of
// date that is set, such as "@due 30/12/2026".
std::string formatTodos(const std::vector<Todo> &todos);
std::vector<Todo> parseTodos(const std::string &content);

// The text of dump.txt, which is the same without the nesting, notes and dates.
std::string formatDump(const std::vector<DumpItem> &items);
std::vector<DumpItem> parseDump(const std::string &content);
