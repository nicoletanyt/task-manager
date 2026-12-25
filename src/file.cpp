#include "file.hpp"
#include <cstdio>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>
using namespace std;

string dataFolder() {
    error_code error;
    filesystem::path app = filesystem::read_symlink("/proc/self/exe", error);
    if (error)
        return "../data";
    return (app.parent_path().parent_path() / "data").string();
}

string fileName(const string &path) {
    return filesystem::path(path).filename().string();
}

optional<string> loadFile(const string &path) {
    ifstream file(path);
    if (!file.is_open()) {
        error_code error;
        bool isMissing = !filesystem::exists(path, error) && !error;
        return isMissing ? optional<string>("") : nullopt;
    }
    string content, line;
    while (getline(file, line))
        content += line + "\n";
    return file.bad() ? nullopt : optional<string>(content);
}

bool writeFileAtomically(const string &path, const string &content,
                         bool isPrivate) {
    // replace what a link points to, not the link itself
    error_code error;
    filesystem::path resolved = filesystem::canonical(path, error);
    string target = error ? path : resolved.string();

    string temporary = target + ".tmp";
    unlink(temporary.c_str());
    int file = open(temporary.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC,
                    isPrivate ? 0600 : 0666);
    if (file == -1)
        return false;

    struct stat existing;
    bool isReady = isPrivate || stat(target.c_str(), &existing) != 0 ||
                   fchmod(file, existing.st_mode & 0777) == 0;
    size_t written = 0;
    while (isReady && written < content.size()) {
        ssize_t count =
            write(file, content.data() + written, content.size() - written);
        if (count <= 0)
            break;
        written += count;
    }
    bool isClosed = close(file) == 0;
    if (isReady && isClosed && written == content.size() &&
        rename(temporary.c_str(), target.c_str()) == 0)
        return true;
    unlink(temporary.c_str());
    return false;
}
