#pragma once

#include <optional>
#include <string>

// The data folder next to the one that the app is in, such as build/. It doesn't
// depend on where the app is started from.
std::string dataFolder();

// for messages, without the folders
std::string fileName(const std::string &path);

// The content of a file, which is empty when it doesn't exist. Returns nothing
// if there is a file that can't be read, which shouldn't be replaced then.
std::optional<std::string> loadFile(const std::string &path);

// Replaces the file in one step, so that a failed write can't lose the old one.
// Keeps the permissions of a file that exists, unless it is private: then only
// the user can read it. Returns false if it fails.
bool writeFileAtomically(const std::string &path, const std::string &content,
                         bool isPrivate = false);
