// speech.hpp - text-to-speech ("read the question aloud").
//
// The implementation is in speech.cpp. It uses the speech engine of the operating system:
//   Windows: PowerShell + System.Speech (voices installed in Windows Settings)
//   macOS:   the `say` command
//   Linux:   the `espeak-ng` command (must be installed)
// Speaking happens in a separate process, so the game never freezes while a text is read.
//
// NOTE: speech.cpp includes <windows.h> on Windows, whose macros clash with raylib, so
// this header deliberately does not include raylib.h and speech.cpp must never do it either.

#pragma once

#include <string>

// What went wrong with the last speech request.
enum class SpeechError {
    None = 0,
    Failed = 1,   // the speech engine could not be started or crashed
    NoVoice = 2   // the system has no voice for the requested language
};

// Starts reading `utf8Text` aloud in the language `langCode` ("ru", "uk" or "en").
// A text that is still being read is stopped first. Returns immediately.
void SpeechSpeak(const std::string& utf8Text, const char* langCode);

// Stops speaking (does nothing if nothing is being read).
void SpeechStop();

// True while a text is being read. Call it regularly (every frame): it also notices that
// the speaking process has finished and records a possible error.
bool SpeechIsSpeaking();

// Returns the error that happened since the previous call (SpeechError::None if none).
SpeechError SpeechTakeError();
