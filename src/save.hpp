// save.hpp - the player's progress (coins, purchases, settings) and saving it to a file.

#pragma once

#include <algorithm>  // std::clamp, std::max
#include <array>
#include <cstddef>
#include <fstream>    // reading and writing files
#include <string>

#include "strings.hpp"

// ---------------------------------------------------------------------------
// Game rules and the shop catalog
// ---------------------------------------------------------------------------
constexpr int STYLE_COUNT = 4;          // number of button designs
constexpr int MUSIC_COUNT = 3;          // number of music tracks
constexpr int CORRECT_PER_REWARD = 5;   // every N correct answers...
constexpr int COINS_PER_REWARD = 10;    // ...the player receives this many coins

// Prices. The first item (price 0) is free. The item names are in strings.hpp
// (Str::STYLE_NAME_0.. and Str::MUSIC_NAME_0..).
constexpr std::array<int, STYLE_COUNT> STYLE_PRICES = {0, 20, 30, 40};

constexpr std::array<int, MUSIC_COUNT> MUSIC_PRICES = {0, 20, 30};

// ---------------------------------------------------------------------------
// Data remembered between game launches
// ---------------------------------------------------------------------------
struct SaveData {
    int coins = 0;               // coins
    int correctProgress = 0;     // correct answers collected towards the next reward (0..4)
    std::array<bool, STYLE_COUNT> ownedStyles = {true, false, false, false};  // what has been bought
    std::array<bool, MUSIC_COUNT> ownedMusic = {true, false, false};
    int selectedStyle = 0;       // selected button design
    int selectedMusic = 0;       // selected music track
    float musicVolume = 0.5f;    // music volume 0..1
    float sfxVolume = 0.8f;      // sound effects volume 0..1
    bool effects = true;         // particles and screen shake enabled
    bool fullscreen = true;      // true: fullscreen, false: normal window
    int bestStreak = 0;          // record: most questions answered correctly in a row
    Lang lang = Lang::Ru;        // interface and question language
    bool voice = true;           // read questions aloud automatically
};

// The save file lives next to the program.
constexpr const char* SAVE_FILE = "save.txt";

// template: one function works with arrays of any size N.
// Turns an array of flags into a string such as "1010".
template <std::size_t N>
std::string FlagsToString(const std::array<bool, N>& flags) {
    std::string text;
    for (bool flag : flags) {
        text += flag ? '1' : '0';
    }
    return text;
}

// The reverse operation: the string "1010" -> an array of flags.
template <std::size_t N>
void StringToFlags(const std::string& text, std::array<bool, N>& flags) {
    for (std::size_t i = 0; i < N && i < text.size(); ++i) {
        flags[i] = (text[i] == '1');
    }
}

// Forces the data into valid ranges (in case the file was edited by hand).
inline void FixSaveData(SaveData& d) {
    d.coins = std::max(d.coins, 0);
    d.bestStreak = std::max(d.bestStreak, 0);
    d.correctProgress = std::clamp(d.correctProgress, 0, CORRECT_PER_REWARD - 1);
    d.musicVolume = std::clamp(d.musicVolume, 0.0f, 1.0f);
    d.sfxVolume = std::clamp(d.sfxVolume, 0.0f, 1.0f);

    d.ownedStyles[0] = true;  // the free items are always available
    d.ownedMusic[0] = true;

    d.selectedStyle = std::clamp(d.selectedStyle, 0, STYLE_COUNT - 1);
    if (!d.ownedStyles[d.selectedStyle]) d.selectedStyle = 0;
    d.selectedMusic = std::clamp(d.selectedMusic, 0, MUSIC_COUNT - 1);
    if (!d.ownedMusic[d.selectedMusic]) d.selectedMusic = 0;
}

// Writes the progress to a file: one "key value" line per setting.
inline void SaveGame(const SaveData& d) {
    std::ofstream out(SAVE_FILE);
    if (!out) return;  // could not open the file - silently give up
    out << "coins " << d.coins << "\n";
    out << "progress " << d.correctProgress << "\n";
    out << "styles " << FlagsToString(d.ownedStyles) << "\n";
    out << "music " << FlagsToString(d.ownedMusic) << "\n";
    out << "style " << d.selectedStyle << "\n";
    out << "track " << d.selectedMusic << "\n";
    out << "musicVolume " << d.musicVolume << "\n";
    out << "sfxVolume " << d.sfxVolume << "\n";
    out << "effects " << (d.effects ? 1 : 0) << "\n";
    out << "fullscreen " << (d.fullscreen ? 1 : 0) << "\n";
    out << "best " << d.bestStreak << "\n";
    out << "lang " << LangCode(d.lang) << "\n";
    out << "voice " << (d.voice ? 1 : 0) << "\n";
}

// Reads the progress from a file. If there is no file, returns the default values.
inline SaveData LoadGame() {
    SaveData d;
    std::ifstream in(SAVE_FILE);
    if (!in) return d;

    std::string key;
    while (in >> key) {  // read the key word, then its value
        if (key == "coins") {
            in >> d.coins;
        } else if (key == "progress") {
            in >> d.correctProgress;
        } else if (key == "styles") {
            std::string flags;
            in >> flags;
            StringToFlags(flags, d.ownedStyles);
        } else if (key == "music") {
            std::string flags;
            in >> flags;
            StringToFlags(flags, d.ownedMusic);
        } else if (key == "style") {
            in >> d.selectedStyle;
        } else if (key == "track") {
            in >> d.selectedMusic;
        } else if (key == "musicVolume") {
            in >> d.musicVolume;
        } else if (key == "sfxVolume") {
            in >> d.sfxVolume;
        } else if (key == "effects") {
            int value = 1;
            in >> value;
            d.effects = (value != 0);
        } else if (key == "fullscreen") {
            int value = 1;
            in >> value;
            d.fullscreen = (value != 0);
        } else if (key == "best") {
            in >> d.bestStreak;
        } else if (key == "lang") {
            std::string code;
            in >> code;
            code.resize(2, ' ');  // protects against too short values
            d.lang = LangFromCode(code.c_str(), code.c_str() + 1);
        } else if (key == "voice") {
            int value = 1;
            in >> value;
            d.voice = (value != 0);
        } else {
            std::string ignored;  // unknown key - skip the line
            std::getline(in, ignored);
        }
    }
    FixSaveData(d);
    return d;
}
