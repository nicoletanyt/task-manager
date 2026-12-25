#pragma once

#include <optional>
#include <string>
using namespace std;

// The content of a file, which is empty when it doesn't exist. Returns nothing
// if there is a file that can't be read, which shouldn't be replaced then.
optional<string> loadFile(const string &path);

// Replaces the file in one step, so that a failed write can't lose the old one.
// Keeps the permissions of a file that exists, unless it is private: then only
// the user can read it. Returns false if it fails.
bool writeFileAtomically(const string &path, const string &content,
                         bool isPrivate = false);
