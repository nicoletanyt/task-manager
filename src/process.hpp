#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>
using namespace std;

struct ProcessResult {
    int exitCode;
    string output;
};

// Runs a program without a shell, and waits until it closes its output. Secrets
// belong in the input, since other users can see the arguments. Returns nothing
// if it can't start, or if isCancelled returned true, which also kills it.
optional<ProcessResult> runProcess(const vector<string> &arguments,
                                   const string &input,
                                   const function<bool()> &isCancelled);

// Opens a link in the default browser, without waiting for it. Only accepts
// http and https links.
bool openInBrowser(const string &link);
