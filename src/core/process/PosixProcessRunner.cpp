#include "synapse/core/process/PosixProcessRunner.hpp"

#include <array>
#include <cerrno>
#include <cstdlib>
#include <poll.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

namespace synapse::core::process {

namespace {

void closePipe(int& fd) {
    if (fd >= 0) {
        ::close(fd);
        fd = -1;
    }
}

}

ProcessResult PosixProcessRunner::run(
    const std::vector<std::string>& args,
    const std::filesystem::path& workingDir,
    const std::string& stdIn) const {
    ProcessResult result;
    if (args.empty()) {
        result.stdErr = "Empty command arguments";
        return result;
    }

    int inPipe[2] = {-1, -1};
    int outPipe[2] = {-1, -1};
    int errPipe[2] = {-1, -1};

    if (::pipe(inPipe) != 0 || ::pipe(outPipe) != 0 || ::pipe(errPipe) != 0) {
        closePipe(inPipe[0]);
        closePipe(inPipe[1]);
        closePipe(outPipe[0]);
        closePipe(outPipe[1]);
        closePipe(errPipe[0]);
        closePipe(errPipe[1]);
        result.stdErr = "Failed to create process pipes";
        return result;
    }

    const pid_t pid = ::fork();
    if (pid < 0) {
        closePipe(inPipe[0]);
        closePipe(inPipe[1]);
        closePipe(outPipe[0]);
        closePipe(outPipe[1]);
        closePipe(errPipe[0]);
        closePipe(errPipe[1]);
        result.stdErr = "Failed to fork child process";
        return result;
    }

    if (pid == 0) {
        ::dup2(inPipe[0], STDIN_FILENO);
        ::dup2(outPipe[1], STDOUT_FILENO);
        ::dup2(errPipe[1], STDERR_FILENO);

        closePipe(inPipe[0]);
        closePipe(inPipe[1]);
        closePipe(outPipe[0]);
        closePipe(outPipe[1]);
        closePipe(errPipe[0]);
        closePipe(errPipe[1]);

        if (!workingDir.empty()) {
            if (::chdir(workingDir.c_str()) != 0) {
                ::_exit(126);
            }
        }

        std::vector<char*> argv;
        argv.reserve(args.size() + 1);
        for (const auto& arg : args) {
            argv.push_back(const_cast<char*>(arg.c_str()));
        }
        argv.push_back(nullptr);

        ::execvp(argv[0], argv.data());
        ::_exit(127);
    }

    closePipe(inPipe[0]);
    closePipe(outPipe[1]);
    closePipe(errPipe[1]);

    if (!stdIn.empty()) {
        std::size_t written = 0;
        while (written < stdIn.size()) {
            const ssize_t n = ::write(inPipe[1], stdIn.data() + written, stdIn.size() - written);
            if (n <= 0) {
                break;
            }
            written += static_cast<std::size_t>(n);
        }
    }
    closePipe(inPipe[1]);

    std::array<char, 4096> buffer{};
    while (outPipe[0] >= 0 || errPipe[0] >= 0) {
        struct pollfd fds[2];
        int nfds = 0;
        int outIdx = -1;
        int errIdx = -1;

        if (outPipe[0] >= 0) {
            outIdx = nfds;
            fds[nfds].fd = outPipe[0];
            fds[nfds].events = POLLIN;
            fds[nfds].revents = 0;
            ++nfds;
        }
        if (errPipe[0] >= 0) {
            errIdx = nfds;
            fds[nfds].fd = errPipe[0];
            fds[nfds].events = POLLIN;
            fds[nfds].revents = 0;
            ++nfds;
        }

        const int ready = ::poll(fds, static_cast<nfds_t>(nfds), -1);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }

        if (outIdx >= 0 && (fds[outIdx].revents & (POLLIN | POLLHUP | POLLERR))) {
            const ssize_t n = ::read(outPipe[0], buffer.data(), buffer.size());
            if (n > 0) {
                result.stdOut.append(buffer.data(), static_cast<std::size_t>(n));
            } else {
                closePipe(outPipe[0]);
            }
        }
        if (errIdx >= 0 && (fds[errIdx].revents & (POLLIN | POLLHUP | POLLERR))) {
            const ssize_t n = ::read(errPipe[0], buffer.data(), buffer.size());
            if (n > 0) {
                result.stdErr.append(buffer.data(), static_cast<std::size_t>(n));
            } else {
                closePipe(errPipe[0]);
            }
        }
    }

    closePipe(outPipe[0]);
    closePipe(errPipe[0]);

    int status = 0;
    while (::waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
    if (WIFEXITED(status)) {
        result.exitCode = WEXITSTATUS(status);
    } else {
        result.exitCode = -1;
    }
    return result;
}

}
