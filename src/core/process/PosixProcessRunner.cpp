#include "synapse/core/process/PosixProcessRunner.hpp"
#include "synapse/core/process/ProcessRunnerFactory.hpp"

#include <array>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <poll.h>
#include <sys/resource.h>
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

std::unique_ptr<IProcessRunner> createDefaultProcessRunner() {
    return std::make_unique<PosixProcessRunner>();
}

ProcessResult PosixProcessRunner::run(
    const std::vector<std::string>& args,
    const std::filesystem::path& workingDir,
    const std::string& stdIn) const {
    ProcessOptions options;
    options.workingDir = workingDir;
    options.stdIn = stdIn;
    return runStreaming(args, options, {}, nullptr);
}

ProcessResult PosixProcessRunner::runStreaming(
    const std::vector<std::string>& args,
    const ProcessOptions& options,
    const OutputChunkCallback& onOutput,
    const std::atomic<bool>* cancelFlag) const {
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
        ::setpgid(0, 0);
        if (options.lowPriority) {
            ::setpriority(PRIO_PROCESS, 0, 10);
        }

        ::dup2(inPipe[0], STDIN_FILENO);
        ::dup2(outPipe[1], STDOUT_FILENO);
        ::dup2(errPipe[1], STDERR_FILENO);

        closePipe(inPipe[0]);
        closePipe(inPipe[1]);
        closePipe(outPipe[0]);
        closePipe(outPipe[1]);
        closePipe(errPipe[0]);
        closePipe(errPipe[1]);

        if (!options.workingDir.empty()) {
            if (::chdir(options.workingDir.c_str()) != 0) {
                ::_exit(126);
            }
        }

        for (const auto& [key, val] : options.envOverrides) {
            ::setenv(key.c_str(), val.c_str(), 1);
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

    ::setpgid(pid, pid);
    closePipe(inPipe[0]);
    closePipe(outPipe[1]);
    closePipe(errPipe[1]);

    if (!options.stdIn.empty()) {
        std::size_t written = 0;
        while (written < options.stdIn.size()) {
            const ssize_t n = ::write(inPipe[1], options.stdIn.data() + written, options.stdIn.size() - written);
            if (n <= 0) {
                break;
            }
            written += static_cast<std::size_t>(n);
        }
    }
    closePipe(inPipe[1]);

    bool cancelSent = false;
    int cancelTicks = 0;
    std::array<char, 4096> buffer{};
    while (outPipe[0] >= 0 || errPipe[0] >= 0) {
        if (cancelFlag != nullptr && cancelFlag->load()) {
            if (!cancelSent) {
                ::kill(-pid, SIGTERM);
                cancelSent = true;
            } else if (++cancelTicks > 15) {
                ::kill(-pid, SIGKILL);
            }
        }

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

        const int timeoutMs = (cancelFlag != nullptr) ? 80 : -1;
        const int ready = ::poll(fds, static_cast<nfds_t>(nfds), timeoutMs);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            break;
        }
        if (ready == 0) {
            continue;
        }

        if (outIdx >= 0 && (fds[outIdx].revents & (POLLIN | POLLHUP | POLLERR))) {
            const ssize_t n = ::read(outPipe[0], buffer.data(), buffer.size());
            if (n > 0) {
                const std::string chunk(buffer.data(), static_cast<std::size_t>(n));
                result.stdOut.append(chunk);
                if (onOutput) {
                    onOutput(chunk, false);
                }
            } else {
                closePipe(outPipe[0]);
            }
        }
        if (errIdx >= 0 && (fds[errIdx].revents & (POLLIN | POLLHUP | POLLERR))) {
            const ssize_t n = ::read(errPipe[0], buffer.data(), buffer.size());
            if (n > 0) {
                const std::string chunk(buffer.data(), static_cast<std::size_t>(n));
                result.stdErr.append(chunk);
                if (onOutput) {
                    onOutput(chunk, true);
                }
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
    } else if (WIFSIGNALED(status)) {
        result.exitCode = 128 + WTERMSIG(status);
    } else {
        result.exitCode = -1;
    }
    return result;
}

}
