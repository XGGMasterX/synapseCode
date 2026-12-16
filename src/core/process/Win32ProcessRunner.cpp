#include "synapse/core/process/Win32ProcessRunner.hpp"
#include "synapse/core/process/ProcessRunnerFactory.hpp"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <algorithm>
#include <array>
#include <cwctype>
#include <map>
#include <string>
#include <vector>

namespace synapse::core::process {

namespace {

std::wstring utf8ToWide(const std::string& input) {
    if (input.empty()) {
        return {};
    }
    const int needed = ::MultiByteToWideChar(
        CP_UTF8, 0, input.data(), static_cast<int>(input.size()), nullptr, 0);
    if (needed <= 0) {
        return {};
    }
    std::wstring result(static_cast<std::size_t>(needed), L'\0');
    ::MultiByteToWideChar(
        CP_UTF8, 0, input.data(), static_cast<int>(input.size()), result.data(), needed);
    return result;
}

std::wstring toLowerWide(std::wstring s) {
    std::transform(s.begin(), s.end(), s.begin(), [](wchar_t ch) {
        return static_cast<wchar_t>(std::towlower(ch));
    });
    return s;
}

std::wstring quoteWindowsArg(const std::wstring& arg) {
    if (!arg.empty() && arg.find_first_of(L" \t\n\v\"") == std::wstring::npos) {
        return arg;
    }
    std::wstring out = L"\"";
    for (auto it = arg.begin();; ++it) {
        std::size_t backslashes = 0;
        while (it != arg.end() && *it == L'\\') {
            ++it;
            ++backslashes;
        }
        if (it == arg.end()) {
            out.append(backslashes * 2, L'\\');
            break;
        }
        if (*it == L'"') {
            out.append(backslashes * 2 + 1, L'\\');
            out.push_back(L'"');
        } else {
            out.append(backslashes, L'\\');
            out.push_back(*it);
        }
    }
    out.push_back(L'"');
    return out;
}

std::wstring buildCommandLine(const std::vector<std::string>& args) {
    std::wstring cmd;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (i > 0) {
            cmd.push_back(L' ');
        }
        cmd += quoteWindowsArg(utf8ToWide(args[i]));
    }
    return cmd;
}

std::vector<wchar_t> buildEnvironmentBlock(
    const std::unordered_map<std::string, std::string>& overrides) {
    if (overrides.empty()) {
        return {};
    }
    struct EnvEntry {
        std::wstring key;
        std::wstring val;
    };
    std::map<std::wstring, EnvEntry> merged;
    if (LPWCH envStrings = ::GetEnvironmentStringsW(); envStrings != nullptr) {
        const wchar_t* cursor = envStrings;
        while (*cursor != L'\0') {
            const std::wstring entry(cursor);
            cursor += entry.size() + 1;
            const std::size_t eq = entry.find(L'=', entry.empty() || entry[0] != L'=' ? 0 : 1);
            if (eq != std::wstring::npos) {
                const std::wstring key = entry.substr(0, eq);
                const std::wstring val = entry.substr(eq + 1);
                merged[toLowerWide(key)] = EnvEntry{key, val};
            }
        }
        ::FreeEnvironmentStringsW(envStrings);
    }
    for (const auto& [k, v] : overrides) {
        const std::wstring wk = utf8ToWide(k);
        merged[toLowerWide(wk)] = EnvEntry{wk, utf8ToWide(v)};
    }

    std::vector<wchar_t> block;
    for (const auto& [lowerKey, item] : merged) {
        block.insert(block.end(), item.key.begin(), item.key.end());
        block.push_back(L'=');
        block.insert(block.end(), item.val.begin(), item.val.end());
        block.push_back(L'\0');
    }
    block.push_back(L'\0');
    return block;
}

void drainPipeNonBlocking(
    HANDLE pipe,
    bool isErr,
    std::string& accumulator,
    const OutputChunkCallback& onOutput) {
    if (pipe == nullptr || pipe == INVALID_HANDLE_VALUE) {
        return;
    }
    std::array<char, 4096> buffer{};
    for (;;) {
        DWORD available = 0;
        if (!::PeekNamedPipe(pipe, nullptr, 0, nullptr, &available, nullptr) || available == 0) {
            break;
        }
        DWORD bytesRead = 0;
        const DWORD toRead = static_cast<DWORD>(std::min<std::size_t>(available, buffer.size()));
        if (!::ReadFile(pipe, buffer.data(), toRead, &bytesRead, nullptr) || bytesRead == 0) {
            break;
        }
        const std::string chunk(buffer.data(), static_cast<std::size_t>(bytesRead));
        accumulator.append(chunk);
        if (onOutput) {
            onOutput(chunk, isErr);
        }
    }
}

void closeHandleSafe(HANDLE& h) {
    if (h != nullptr && h != INVALID_HANDLE_VALUE) {
        ::CloseHandle(h);
        h = nullptr;
    }
}

}

std::unique_ptr<IProcessRunner> createDefaultProcessRunner() {
    return std::make_unique<Win32ProcessRunner>();
}

ProcessResult Win32ProcessRunner::run(
    const std::vector<std::string>& args,
    const std::filesystem::path& workingDir,
    const std::string& stdIn) const {
    ProcessOptions options;
    options.workingDir = workingDir;
    options.stdIn = stdIn;
    return runStreaming(args, options, {}, nullptr);
}

ProcessResult Win32ProcessRunner::runStreaming(
    const std::vector<std::string>& args,
    const ProcessOptions& options,
    const OutputChunkCallback& onOutput,
    const std::atomic<bool>* cancelFlag) const {
    ProcessResult result;
    if (args.empty()) {
        result.stdErr = "Empty command arguments";
        return result;
    }

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE inRead = nullptr;
    HANDLE inWrite = nullptr;
    HANDLE outRead = nullptr;
    HANDLE outWrite = nullptr;
    HANDLE errRead = nullptr;
    HANDLE errWrite = nullptr;

    if (!::CreatePipe(&inRead, &inWrite, &sa, 0) ||
        !::CreatePipe(&outRead, &outWrite, &sa, 0) ||
        !::CreatePipe(&errRead, &errWrite, &sa, 0)) {
        closeHandleSafe(inRead);
        closeHandleSafe(inWrite);
        closeHandleSafe(outRead);
        closeHandleSafe(outWrite);
        closeHandleSafe(errRead);
        closeHandleSafe(errWrite);
        result.stdErr = "Failed to create process pipes";
        return result;
    }

    ::SetHandleInformation(inWrite, HANDLE_FLAG_INHERIT, 0);
    ::SetHandleInformation(outRead, HANDLE_FLAG_INHERIT, 0);
    ::SetHandleInformation(errRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = inRead;
    si.hStdOutput = outWrite;
    si.hStdError = errWrite;

    PROCESS_INFORMATION pi{};
    std::wstring cmdLine = buildCommandLine(args);
    std::vector<wchar_t> cmdBuf(cmdLine.begin(), cmdLine.end());
    cmdBuf.push_back(L'\0');

    std::wstring workDirW = options.workingDir.empty() ? std::wstring{} : options.workingDir.wstring();
    std::vector<wchar_t> envBlock = buildEnvironmentBlock(options.envOverrides);

    DWORD creationFlags = CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT;
    if (options.lowPriority) {
        creationFlags |= BELOW_NORMAL_PRIORITY_CLASS;
    }

    const BOOL created = ::CreateProcessW(
        nullptr,
        cmdBuf.data(),
        nullptr,
        nullptr,
        TRUE,
        creationFlags,
        envBlock.empty() ? nullptr : envBlock.data(),
        workDirW.empty() ? nullptr : workDirW.c_str(),
        &si,
        &pi);

    closeHandleSafe(inRead);
    closeHandleSafe(outWrite);
    closeHandleSafe(errWrite);

    if (!created) {
        const DWORD errCode = ::GetLastError();
        closeHandleSafe(inWrite);
        closeHandleSafe(outRead);
        closeHandleSafe(errRead);
        result.exitCode = -1;
        result.stdErr = "CreateProcessW failed with error code " + std::to_string(errCode);
        return result;
    }

    HANDLE job = ::CreateJobObjectW(nullptr, nullptr);
    if (job != nullptr) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};
        jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        ::SetInformationJobObject(job, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli));
        ::AssignProcessToJobObject(job, pi.hProcess);
    }

    if (!options.stdIn.empty()) {
        std::size_t written = 0;
        while (written < options.stdIn.size()) {
            DWORD chunkWritten = 0;
            const DWORD remaining = static_cast<DWORD>(options.stdIn.size() - written);
            if (!::WriteFile(inWrite, options.stdIn.data() + written, remaining, &chunkWritten, nullptr) ||
                chunkWritten == 0) {
                break;
            }
            written += static_cast<std::size_t>(chunkWritten);
        }
    }
    closeHandleSafe(inWrite);

    bool cancelled = false;
    for (;;) {
        if (cancelFlag != nullptr && cancelFlag->load() && !cancelled) {
            cancelled = true;
            if (job != nullptr) {
                ::TerminateJobObject(job, 1);
            } else {
                ::TerminateProcess(pi.hProcess, 1);
            }
        }

        drainPipeNonBlocking(outRead, false, result.stdOut, onOutput);
        drainPipeNonBlocking(errRead, true, result.stdErr, onOutput);

        if (::WaitForSingleObject(pi.hProcess, 0) == WAIT_OBJECT_0) {
            break;
        }
        ::Sleep(15);
    }

    drainPipeNonBlocking(outRead, false, result.stdOut, onOutput);
    drainPipeNonBlocking(errRead, true, result.stdErr, onOutput);

    DWORD exitCode = 0;
    if (::GetExitCodeProcess(pi.hProcess, &exitCode)) {
        result.exitCode = static_cast<int>(exitCode);
    } else {
        result.exitCode = -1;
    }

    closeHandleSafe(outRead);
    closeHandleSafe(errRead);
    closeHandleSafe(pi.hThread);
    closeHandleSafe(pi.hProcess);
    closeHandleSafe(job);
    return result;
}

}
