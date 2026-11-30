// speech.cpp - text-to-speech implementation (see speech.hpp).
//
// Do NOT include raylib.h here: <windows.h> and raylib define functions with the same
// names (DrawTextEx, CloseWindow, Rectangle...) which breaks compilation.

#include "speech.hpp"

#include <string>

#ifdef _WIN32
// ---------------------------------------------------------------------------
// Windows: run PowerShell with the System.Speech synthesizer in a hidden window.
// ---------------------------------------------------------------------------
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace {

HANDLE g_process = nullptr;               // handle of the running PowerShell process
SpeechError g_error = SpeechError::None;  // last error, returned by SpeechTakeError()

// Converts UTF-8 text to the UTF-16 strings used by the Windows API.
std::wstring Widen(const std::string& text) {
    if (text.empty()) return std::wstring();
    const int size = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0);
    if (size <= 0) return std::wstring();
    std::wstring wide(static_cast<std::size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), &wide[0], size);
    return wide;
}

// Writes the text to a temporary UTF-8 file. Passing text through a file avoids every
// problem with quotes and special characters on the command line.
bool WriteTempText(const std::string& text, std::wstring& pathOut) {
    wchar_t tempDir[MAX_PATH + 1] = {0};
    const DWORD length = GetTempPathW(MAX_PATH, tempDir);
    if (length == 0 || length > MAX_PATH) return false;
    pathOut = std::wstring(tempDir) + L"programming_trivia_tts.txt";

    HANDLE file = CreateFileW(pathOut.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const BOOL ok = WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
    CloseHandle(file);
    return ok != FALSE && written == text.size();
}

// The PowerShell script. It picks an installed voice whose language matches
// $env:TRIVIA_TTS_LANG and reads the file $env:TRIVIA_TTS_FILE.
// Exit code 3 means "no voice for this language", 1 means any other failure.
const wchar_t* const SCRIPT =
    L"$ErrorActionPreference = 'Stop'; "
    L"try { "
    L"Add-Type -AssemblyName System.Speech; "
    L"$s = New-Object System.Speech.Synthesis.SpeechSynthesizer; "
    L"$v = $s.GetInstalledVoices() | Where-Object { $_.Enabled -and "
    L"$_.VoiceInfo.Culture.TwoLetterISOLanguageName -eq $env:TRIVIA_TTS_LANG } | Select-Object -First 1; "
    L"if (-not $v) { exit 3 }; "
    L"$s.SelectVoice($v.VoiceInfo.Name); "
    L"$s.Speak([IO.File]::ReadAllText($env:TRIVIA_TTS_FILE, [Text.Encoding]::UTF8)); "
    L"} catch { exit 1 }";

void CloseProcessHandle() {
    if (g_process != nullptr) {
        CloseHandle(g_process);
        g_process = nullptr;
    }
}

}  // namespace

void SpeechStop() {
    if (g_process != nullptr) {
        TerminateProcess(g_process, 0);
        CloseProcessHandle();
    }
}

void SpeechSpeak(const std::string& utf8Text, const char* langCode) {
    SpeechStop();

    std::wstring textPath;
    if (!WriteTempText(utf8Text, textPath)) {
        g_error = SpeechError::Failed;
        return;
    }
    // The child process inherits these environment variables.
    SetEnvironmentVariableW(L"TRIVIA_TTS_FILE", textPath.c_str());
    SetEnvironmentVariableW(L"TRIVIA_TTS_LANG", Widen(langCode).c_str());

    std::wstring command =
        L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command \"";
    command += SCRIPT;
    command += L"\"";

    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION info{};

    // CreateProcessW may modify the command line buffer, so it must be writable.
    std::wstring mutableCommand = command;
    const BOOL started = CreateProcessW(nullptr, &mutableCommand[0], nullptr, nullptr, FALSE,
                                        CREATE_NO_WINDOW, nullptr, nullptr, &startup, &info);
    if (!started) {
        g_error = SpeechError::Failed;
        return;
    }
    CloseHandle(info.hThread);  // we only need the process handle
    g_process = info.hProcess;
}

bool SpeechIsSpeaking() {
    if (g_process == nullptr) return false;
    if (WaitForSingleObject(g_process, 0) == WAIT_TIMEOUT) return true;  // still running

    DWORD exitCode = 0;
    GetExitCodeProcess(g_process, &exitCode);
    CloseProcessHandle();
    if (exitCode == 3) {
        g_error = SpeechError::NoVoice;
    } else if (exitCode != 0) {
        g_error = SpeechError::Failed;
    }
    return false;
}

SpeechError SpeechTakeError() {
    const SpeechError e = g_error;
    g_error = SpeechError::None;
    return e;
}

#else
// ---------------------------------------------------------------------------
// macOS and Linux: run `say` / `espeak-ng` as a child process and feed it the text
// through a pipe (so special characters in the text can never be misread as options).
// ---------------------------------------------------------------------------
#include <csignal>
#include <cstring>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

namespace {

pid_t g_child = -1;                       // process id of the speaking program, -1 = none
SpeechError g_error = SpeechError::None;  // last error, returned by SpeechTakeError()

}  // namespace

void SpeechStop() {
    if (g_child > 0) {
        kill(g_child, SIGTERM);
        int status = 0;
        waitpid(g_child, &status, 0);  // collect the finished child (no "zombie" processes)
        g_child = -1;
    }
}

void SpeechSpeak(const std::string& utf8Text, const char* langCode) {
    SpeechStop();
    std::signal(SIGPIPE, SIG_IGN);  // writing to a dead child must not kill the game

    const std::string lang = langCode;

    // Build the command. Strings must stay alive until exec, so they are prepared here.
#ifdef __APPLE__
    const char* voice = "Samantha";
    if (lang == "ru") voice = "Milena";
    if (lang == "uk") voice = "Lesya";
    const char* argv[] = {"say", "-v", voice, "-f", "-", nullptr};
#else
    const char* argv[] = {"espeak-ng", "-v", lang.c_str(), "--stdin", nullptr};
#endif

    int fds[2];
    if (pipe(fds) != 0) {
        g_error = SpeechError::Failed;
        return;
    }
    const pid_t pid = fork();
    if (pid < 0) {
        close(fds[0]);
        close(fds[1]);
        g_error = SpeechError::Failed;
        return;
    }
    if (pid == 0) {  // ---- child process ----
        dup2(fds[0], STDIN_FILENO);  // the text arrives on standard input
        close(fds[0]);
        close(fds[1]);
        const int devNull = open("/dev/null", O_WRONLY);
        if (devNull >= 0) {  // silence the program's own messages
            dup2(devNull, STDOUT_FILENO);
            dup2(devNull, STDERR_FILENO);
            close(devNull);
        }
        execvp(argv[0], const_cast<char* const*>(argv));
        _exit(127);  // exec failed: the program is not installed
    }

    // ---- parent process ----
    close(fds[0]);
    std::size_t sent = 0;
    while (sent < utf8Text.size()) {
        const ssize_t n = write(fds[1], utf8Text.data() + sent, utf8Text.size() - sent);
        if (n <= 0) break;
        sent += static_cast<std::size_t>(n);
    }
    close(fds[1]);  // end of text: the speaking program starts talking
    g_child = pid;
}

bool SpeechIsSpeaking() {
    if (g_child <= 0) return false;
    int status = 0;
    const pid_t result = waitpid(g_child, &status, WNOHANG);
    if (result == 0) return true;  // still running
    g_child = -1;
    if (result < 0) return false;  // already collected elsewhere

    if (WIFEXITED(status) && WEXITSTATUS(status) != 0) {
        const int code = WEXITSTATUS(status);
#ifdef __APPLE__
        g_error = (code == 127) ? SpeechError::Failed : SpeechError::NoVoice;  // `say`: unknown voice
#else
        (void)code;
        g_error = SpeechError::Failed;  // espeak-ng missing or crashed
#endif
    } else if (WIFSIGNALED(status)) {
        g_error = SpeechError::Failed;
    }
    return false;
}

SpeechError SpeechTakeError() {
    const SpeechError e = g_error;
    g_error = SpeechError::None;
    return e;
}

#endif
