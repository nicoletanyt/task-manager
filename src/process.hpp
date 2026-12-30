#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

struct ProcessResult {
    int exitCode;
    std::string output;
};

// Runs a program without a shell, and waits until it closes its output. Secrets
// belong in the input, since other users can see the arguments. Returns nothing
// if it can't start, or if isCancelled returned true, which also kills it.
std::optional<ProcessResult>
runProcess(const std::vector<std::string> &arguments, const std::string &input,
           const std::function<bool()> &isCancelled);

// Opens a link in the default browser, without waiting for it. Only accepts
// http and https links.
bool openInBrowser(const std::string &link);

// Copies text with the first of wl-copy, xclip and xsel that works. Returns false
// if none of them do.
bool copyToClipboard(const std::string &text);
