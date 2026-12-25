#pragma once

#include <string>
using namespace std;

// Replaces the file in one step, so that a failed write can't lose the old one.
// Keeps the permissions of a file that exists, unless it is private: then only
// the user can read it. Returns false if it fails.
bool writeFileAtomically(const string &path, const string &content,
                         bool isPrivate = false);
