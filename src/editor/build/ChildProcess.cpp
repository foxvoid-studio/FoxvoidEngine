#include "ChildProcess.hpp"

#include <cstdio>

#ifndef _WIN32
#include <cerrno>
#include <chrono>
#include <thread>

#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

extern char** environ;
#endif

namespace {
    // Cuts the raw output into lines
    class LineSplitter {
        public:
            explicit LineSplitter(const ChildProcess::LineCallback& onLine) : m_onLine(onLine) {}

            void Append(const char* data, size_t size) {
                m_pending.append(data, size);

                size_t start = 0;
                size_t end;
                while ((end = m_pending.find('\n', start)) != std::string::npos) {
                    m_onLine(m_pending.substr(start, end - start));
                    start = end + 1;
                }
                m_pending.erase(0, start);
            }

            // Sends the last line if it does not end with a newline
            void Finish() {
                if (!m_pending.empty()) m_onLine(m_pending);
                m_pending.clear();
            }

        private:
            const ChildProcess::LineCallback& m_onLine;
            std::string m_pending;
    };
}

#ifdef _WIN32

int ChildProcess::Run(const std::string& command, const LineCallback& onLine, const std::atomic<bool>& cancel) {
    if (cancel) return -1;

    FILE* pipe = popen((command + " 2>&1").c_str(), "r");
    if (!pipe) return -1;

    LineSplitter lines(onLine);
    char buffer[256];
    while (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        lines.Append(buffer, std::char_traits<char>::length(buffer));
    }
    lines.Finish();

    // popen() gives no way to stop the command: the interruption only takes effect here
    int exitCode = pclose(pipe);
    return cancel ? -1 : exitCode;
}

#else

namespace {
    constexpr int POLL_INTERVAL_MS = 50;
    constexpr auto TERMINATION_DELAY = std::chrono::seconds(2);

    // Starts the command in its own process group. Returns its process ID, or -1.
    pid_t Spawn(const std::string& command, int outputFd) {
        posix_spawn_file_actions_t actions;
        posix_spawn_file_actions_init(&actions);
        // No keyboard input: reading the terminal from another process group would suspend the command
        posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
        posix_spawn_file_actions_adddup2(&actions, outputFd, STDOUT_FILENO);
        posix_spawn_file_actions_adddup2(&actions, outputFd, STDERR_FILENO);

        // A process group of its own lets us signal cmake, make and the compilers all at once
        posix_spawnattr_t attributes;
        posix_spawnattr_init(&attributes);
        posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP);
        posix_spawnattr_setpgroup(&attributes, 0);

        const char* argv[] = { "sh", "-c", command.c_str(), nullptr };
        pid_t pid = -1;
        int error = posix_spawn(&pid, "/bin/sh", &actions, &attributes, const_cast<char* const*>(argv), environ);

        posix_spawnattr_destroy(&attributes);
        posix_spawn_file_actions_destroy(&actions);
        return error == 0 ? pid : -1;
    }

    // Asks the whole group to stop, then kills what is left after a delay
    void TerminateGroup(pid_t pid) {
        kill(-pid, SIGTERM);

        bool reaped = false;
        const auto deadline = std::chrono::steady_clock::now() + TERMINATION_DELAY;
        while (std::chrono::steady_clock::now() < deadline) {
            if (!reaped) reaped = waitpid(pid, nullptr, WNOHANG) == pid;
            // Signal 0 only checks that the group still has members
            if (reaped && kill(-pid, 0) != 0) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }

        kill(-pid, SIGKILL);
        if (!reaped) waitpid(pid, nullptr, 0);
    }
}

int ChildProcess::Run(const std::string& command, const LineCallback& onLine, const std::atomic<bool>& cancel) {
    if (cancel) return -1;

    int fds[2];
    if (pipe(fds) != 0) return -1;

    // Not inherited by the command, which only gets the copies made in Spawn()
    fcntl(fds[0], F_SETFD, FD_CLOEXEC);
    fcntl(fds[1], F_SETFD, FD_CLOEXEC);

    pid_t pid = Spawn(command, fds[1]);
    close(fds[1]);
    if (pid < 0) {
        close(fds[0]);
        return -1;
    }

    LineSplitter lines(onLine);
    char buffer[4096];

    while (!cancel) {
        // Wake up regularly to check 'cancel', even if the command prints nothing
        pollfd descriptor = { fds[0], POLLIN, 0 };
        int ready = poll(&descriptor, 1, POLL_INTERVAL_MS);
        if (ready == 0 || (ready < 0 && errno == EINTR)) continue;
        if (ready < 0) break;

        ssize_t size = read(fds[0], buffer, sizeof(buffer));
        if (size < 0 && errno == EINTR) continue;
        if (size <= 0) break; // End of the output
        lines.Append(buffer, static_cast<size_t>(size));
    }
    lines.Finish();
    close(fds[0]);

    if (cancel) {
        TerminateGroup(pid);
        return -1;
    }

    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) return -1;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

#endif
