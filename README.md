# TriviaGame

A programming trivia game written in **C++20** with [raylib](https://www.raylib.com). Answer questions about programming; a run lasts as long as you keep answering correctly - one wrong answer ends the game. This is a learning project, so the code is heavily commented.

**Current version: 3.1.0** · [Changelog](CHANGELOG.md)

## Features

- **230 built-in questions** in three difficulty tiers, available in **Russian, Ukrainian and English** (choose the language in the settings or with the button in the main menu)
- Difficulty grows with your streak of correct answers; no question repeats within one game
- **Questions are read aloud** by the system's text-to-speech voice (can be switched off; press `R` or click the speaker icon to hear a question again)
- A clean embedded font (Inter) that supports Latin and Cyrillic, including Ukrainian letters
- Main menu: play, shop, settings, about, exit
- Streak mode: the first mistake ends the run, your best streak is saved
- Fullscreen by default; switch between fullscreen and windowed mode in the settings or with F11
- Animations: transitions between questions, button entrance / hover / press effects, confetti and screen shake
- Coins for every 5 correct answers; the shop sells button designs and music tracks
- All music and sound effects are synthesized in code, no audio files needed

## Download and play (Windows)

Open the [Releases](../../releases) page and download **`TriviaGame.exe`** - a single file with everything inside (font, questions, music). Put it in any folder and double-click it. Your progress is saved to `save.txt` next to the exe.

If Windows SmartScreen warns about an unknown publisher, click *More info -> Run anyway* (the exe is not code-signed).

## Build from source

### Requirements

A g++ compiler with C++20 support and the **raylib** library.

**Windows (MSYS2).** Install [MSYS2](https://www.msys2.org), open the **MSYS2 UCRT64** shell and run:

```
pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-raylib mingw-w64-ucrt-x86_64-pkgconf
```

**Linux (Ubuntu/Debian):**

```
sudo apt install g++ pkg-config libraylib-dev espeak-ng
```

**macOS:**

```
brew install raylib pkg-config
```

### Build and run

```
cd src
g++ -std=c++20 main.cpp speech.cpp -o trivia $(pkg-config --cflags --libs raylib)
./trivia
```

On Windows you can also double-click `build_windows.bat`: it builds the game and puts `TriviaGame.exe` plus the DLLs it needs into the `dist` folder.

The single-file `TriviaGame.exe` on the Releases page is built automatically by GitHub Actions (`.github/workflows/build-windows.yml`) with a static raylib, so it needs no DLLs.

## Text-to-speech

The game uses the speech engine of your operating system, so the voices must be installed there:

- **Windows:** PowerShell with `System.Speech`. Install the voices for your languages in *Settings -> Time & language -> Speech*. If no voice is found for the selected language, the game shows a message and stays silent.
- **macOS:** the built-in `say` command (voices Milena for Russian and Lesya for Ukrainian must be downloaded in System Settings).
- **Linux:** the `espeak-ng` package.

Speech can be turned off in the settings.

## Controls

| Action | Keys |
| --- | --- |
| Choose an answer | mouse or `1`-`4` |
| Read the question aloud again | `R` or the speaker icon |
| Skip the pause after an answer | `Space` or `Enter` |
| Back / to the menu | `Esc` |
| Fullscreen / windowed | `F11` |

## Questions

The questions are plain text in `src/questions_en.hpp`, `src/questions_ru.hpp` and `src/questions_uk.hpp`. Every line has the format

```
difficulty|question|correct answer|wrong answer 1|wrong answer 2|wrong answer 3
```

where difficulty is `1` (easy), `2` (medium) or `3` (hard). The three files contain the same questions in the same order. Add a line to each file to add a question.

## Project structure

| File | Purpose |
| --- | --- |
| `src/main.cpp` | game screens and the main loop |
| `src/strings.hpp` | all interface texts in three languages |
| `src/questions.hpp` | question parsing and choosing questions by difficulty |
| `src/questions_*.hpp` | question packs (Russian, Ukrainian, English) |
| `src/speech.hpp`, `src/speech.cpp` | text-to-speech through the operating system |
| `src/ui.hpp` | buttons, animations, font loading, particles |
| `src/font_data.hpp` | embedded Inter font (subset) |
| `src/audio.hpp` | sound and music synthesis |
| `src/save.hpp` | progress saving to `save.txt` |
| `build_windows.bat` | one-click build on Windows (MSYS2) |
| `.github/workflows/build-windows.yml` | builds the single-file Windows exe for each release |
| `fonts/OFL-NOTICE.txt` | license information for the Inter font |

`speech.cpp` is a separate file on purpose: on Windows it includes `windows.h`, whose names clash with raylib, so the two must never be included in the same `.cpp` file.

## Credits

The Inter font is used under the SIL Open Font License 1.1 (see `fonts/OFL-NOTICE.txt`).

## Versions

Every major update gets a version number and a git tag (`v1.0.0`, `v2.0.0`, `v3.0.0`, ...). See [CHANGELOG.md](CHANGELOG.md) for what changed.

---

Developed with AI assistance (Claude).
