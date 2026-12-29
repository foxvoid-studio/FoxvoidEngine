#pragma once

#include <atomic>
#include <functional>
#include <string>

// Runs a shell command and reads its output line by line. It can be interrupted with all its children.
class ChildProcess {
    public:
        using LineCallback = std::function<void(const std::string&)>;

        // Blocks until the command ends, and returns its exit code.
        // Returns -1 if it could not start, was killed, or was interrupted through 'cancel'.
        static int Run(const std::string& command, const LineCallback& onLine, const std::atomic<bool>& cancel);
};
