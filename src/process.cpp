#include "process.hpp"
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <spawn.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
using namespace std;

// starts a program that reads from and writes to these, or to nothing for -1
static optional<pid_t> startProcess(const vector<string> &arguments, int input,
                                    int output) {
    vector<char *> argv;
    for (const string &argument : arguments)
        argv.push_back(const_cast<char *>(argument.c_str()));
    argv.push_back(nullptr);

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    for (auto [file, target] : {pair(input, 0), pair(output, 1), pair(-1, 2)}) {
        if (file == -1)
            posix_spawn_file_actions_addopen(&actions, target, "/dev/null",
                                             O_RDWR, 0);
        else
            posix_spawn_file_actions_adddup2(&actions, file, target);
    }

    pid_t pid;
    int error = posix_spawnp(&pid, argv[0], &actions, nullptr, argv.data(),
                             environ);
    posix_spawn_file_actions_destroy(&actions);
    return error == 0 ? optional<pid_t>(pid) : nullopt;
}

static int waitForExit(pid_t pid) {
    int status = 0;
    waitpid(pid, &status, 0);
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

// sends all of it, and then closes that direction
static void sendInput(int socket, const string &input) {
    size_t sent = 0;
    while (sent < input.size()) {
        ssize_t count = send(socket, input.data() + sent,
                             input.size() - sent, MSG_NOSIGNAL);
        if (count <= 0)
            break;
        sent += count;
    }
    shutdown(socket, SHUT_WR);
}

optional<ProcessResult> runProcess(const vector<string> &arguments,
                                   const string &input,
                                   const function<bool()> &isCancelled) {
    // a socket works both ways, and writing to it doesn't raise a signal when
    // the program has already stopped
    int sockets[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sockets) != 0)
        return nullopt;
    optional<pid_t> pid = startProcess(arguments, sockets[1], sockets[1]);
    close(sockets[1]);
    if (!pid) {
        close(sockets[0]);
        return nullopt;
    }

    sendInput(sockets[0], input);

    ProcessResult result;
    bool wasCancelled = false;
    while (true) {
        if (isCancelled()) {
            kill(*pid, SIGKILL);
            wasCancelled = true;
            break;
        }
        pollfd readable = {sockets[0], POLLIN, 0};
        if (poll(&readable, 1, 50) <= 0)
            continue;
        char buffer[16384];
        ssize_t count = read(sockets[0], buffer, sizeof(buffer));
        if (count <= 0)
            break;
        result.output.append(buffer, count);
    }
    close(sockets[0]);
    result.exitCode = waitForExit(*pid);
    return wasCancelled ? nullopt : optional<ProcessResult>(result);
}

bool openInBrowser(const string &link) {
    if (link.rfind("https://", 0) != 0 && link.rfind("http://", 0) != 0)
        return false;
    // on some desktops, xdg-open only exits together with the browser
    optional<pid_t> pid =
        startProcess({"setsid", "--fork", "xdg-open", link}, -1, -1);
    return pid && waitForExit(*pid) == 0;
}

bool copyToClipboard(const string &text) {
    // These keep running in the background to hold the text, so waiting for their
    // output to close would never end. With setsid, they outlive the terminal.
    const vector<vector<string>> commands = {
        {"setsid", "wl-copy", "--type", "text/plain"},
        {"setsid", "xclip", "-selection", "clipboard"},
        {"setsid", "xsel", "--clipboard", "--input"},
    };
    for (const vector<string> &command : commands) {
        int sockets[2];
        if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, sockets) != 0)
            return false;
        optional<pid_t> pid = startProcess(command, sockets[1], -1);
        close(sockets[1]);
        if (pid)
            sendInput(sockets[0], text);
        close(sockets[0]);
        if (pid && waitForExit(*pid) == 0)
            return true;
    }
    return false;
}
