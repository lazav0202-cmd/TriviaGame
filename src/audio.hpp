// audio.hpp - sound effects and music.
//
// The game has no audio files: every sound is SYNTHESIZED in code. We compute the
// shape of the sound wave for each note and hand it over to raylib.

#pragma once

#include "raylib.h"

#include <algorithm>
#include <cmath>
#include <vector>

constexpr int SAMPLE_RATE = 44100;  // 44100 samples per second - the CD standard

// Note frequencies in hertz. REST is a pause (silence).
namespace Pitch {
constexpr float REST = 0.0f;
constexpr float E3 = 164.81f, G3 = 196.00f, A3 = 220.00f;
constexpr float C4 = 261.63f, E4 = 329.63f, F4 = 349.23f, G4 = 392.00f, A4 = 440.00f, B4 = 493.88f;
constexpr float C5 = 523.25f, D5 = 587.33f, E5 = 659.25f, G5 = 783.99f, A5 = 880.00f, B5 = 987.77f;
constexpr float C6 = 1046.50f, E6 = 1318.51f;
}  // namespace Pitch

// The wave shape determines the "timbre" of a sound.
enum class Waveform { Sine, Square, Triangle };

// One note: frequency and duration in seconds.
struct Note {
    float freq;
    float seconds;
};

// Wave value for the phase `phase` (a number from 0 to 1) - the result is from -1 to 1.
inline float Oscillator(Waveform shape, float phase) {
    switch (shape) {
        case Waveform::Square:
            return phase < 0.5f ? 1.0f : -1.0f;  // harsh "8-bit" sound
        case Waveform::Triangle:
            return 4.0f * std::fabs(phase - 0.5f) - 1.0f;  // soft sound
        default:
            return std::sin(phase * 2.0f * PI);  // pure tone
    }
}

// Turns a list of notes into a ready raylib sound.
inline Sound SynthesizeSound(const std::vector<Note>& notes, Waveform shape, float volume) {
    std::vector<short> samples;  // 16-bit audio samples

    for (const Note& note : notes) {
        const int count = static_cast<int>(note.seconds * static_cast<float>(SAMPLE_RATE));
        float phase = 0.0f;
        for (int i = 0; i < count; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(count);  // note progress 0..1
            // Envelope: fade in quickly at the start and fade out towards the end.
            // Without it there would be unpleasant clicks between notes.
            const float attack = std::min(t / 0.04f, 1.0f);
            const float release = std::min((1.0f - t) / 0.10f, 1.0f);
            const float envelope = attack * release * (1.0f - 0.4f * t);

            float value = 0.0f;
            if (note.freq > 0.0f) {
                value = Oscillator(shape, phase) * envelope * volume;
                phase += note.freq / static_cast<float>(SAMPLE_RATE);
                if (phase >= 1.0f) phase -= 1.0f;
            }
            samples.push_back(static_cast<short>(value * 32767.0f));
        }
    }

    if (samples.empty()) return Sound{};

    Wave wave{};
    wave.frameCount = static_cast<unsigned int>(samples.size());
    wave.sampleRate = SAMPLE_RATE;
    wave.sampleSize = 16;  // bits per sample
    wave.channels = 1;     // mono
    wave.data = samples.data();
    return LoadSoundFromWave(wave);  // raylib copies the data, so `samples` can be freed
}

// A short way to write a melody: a list of frequencies, all notes of equal length.
inline std::vector<Note> Melody(const std::vector<float>& freqs, float noteSeconds) {
    std::vector<Note> notes;
    for (float f : freqs) {
        notes.push_back(Note{f, noteSeconds});
    }
    return notes;
}

// All game sounds in one place.
struct SoundBank {
    bool ready = false;  // false if no audio device is available
    Sound click{};
    Sound correct{};
    Sound wrong{};
    Sound coin{};
    Sound buy{};
    Sound hover{};   // quiet "tick" when hovering a button
    Sound whoosh{};  // transition between questions
    Sound lose{};    // game over
    std::vector<Sound> music;  // music tracks, the index matches the shop
};

// Creates all sounds. Call after InitAudioDevice().
inline SoundBank CreateSoundBank() {
    using namespace Pitch;  // so we can write C5 instead of Pitch::C5

    SoundBank bank;
    bank.ready = IsAudioDeviceReady();
    if (!bank.ready) return bank;

    // Sound effects.
    bank.click = SynthesizeSound({{E5, 0.05f}}, Waveform::Triangle, 0.5f);
    bank.correct = SynthesizeSound({{C5, 0.09f}, {E5, 0.09f}, {G5, 0.09f}, {C6, 0.25f}},
                                   Waveform::Triangle, 0.6f);
    bank.wrong = SynthesizeSound({{C4, 0.12f}, {G3, 0.12f}, {E3, 0.30f}}, Waveform::Square, 0.28f);
    bank.coin = SynthesizeSound({{E5, 0.07f}, {A5, 0.07f}, {B5, 0.07f}, {E6, 0.30f}},
                                Waveform::Sine, 0.5f);
    bank.buy = SynthesizeSound({{A5, 0.06f}, {REST, 0.03f}, {E6, 0.30f}}, Waveform::Triangle, 0.5f);
    bank.hover = SynthesizeSound({{A5, 0.03f}}, Waveform::Sine, 0.25f);
    bank.whoosh = SynthesizeSound({{C4, 0.03f}, {E4, 0.03f}, {G4, 0.03f}, {C5, 0.06f}},
                                  Waveform::Triangle, 0.3f);
    bank.lose = SynthesizeSound({{G4, 0.18f}, {E4, 0.18f}, {C4, 0.18f}, {G3, 0.55f}},
                                Waveform::Triangle, 0.5f);

    // Music tracks (each one loops).
    // 0 - "Calm"
    bank.music.push_back(SynthesizeSound(
        Melody({C4, E4, G4, E4, A3, C4, E4, C4, F4, A4, C5, A4, G4, B4, D5, B4}, 0.42f),
        Waveform::Triangle, 0.35f));
    // 1 - "Arcade"
    bank.music.push_back(SynthesizeSound(
        Melody({C5, E5, G5, E5, C5, E5, G5, E5, A4, C5, E5, C5, A4, C5, E5, C5,
                F4, A4, C5, A4, F4, A4, C5, A4, G4, B4, D5, B4, G4, B4, D5, G5},
               0.13f),
        Waveform::Square, 0.16f));
    // 2 - "Dream"
    bank.music.push_back(SynthesizeSound(
        Melody({A4, C5, E5, C5, F4, A4, C5, A4, G4, B4, D5, B4, E4, G4, B4, G4}, 0.6f),
        Waveform::Sine, 0.4f));

    return bank;
}

// Frees the sounds' memory. Call before CloseAudioDevice().
inline void DestroySoundBank(SoundBank& bank) {
    if (!bank.ready) return;
    UnloadSound(bank.click);
    UnloadSound(bank.correct);
    UnloadSound(bank.wrong);
    UnloadSound(bank.coin);
    UnloadSound(bank.buy);
    UnloadSound(bank.hover);
    UnloadSound(bank.whoosh);
    UnloadSound(bank.lose);
    for (Sound& track : bank.music) {
        UnloadSound(track);
    }
}

// Plays a sound effect at the given volume.
inline void PlayEffect(const SoundBank& bank, const Sound& sound, float volume) {
    if (!bank.ready) return;
    SetSoundVolume(sound, volume);
    PlaySound(sound);
}

// Called every frame: keeps the selected track playing and loops it.
inline void UpdateMusic(const SoundBank& bank, int selected, float volume) {
    if (!bank.ready || bank.music.empty()) return;

    const int count = static_cast<int>(bank.music.size());
    for (int i = 0; i < count; ++i) {
        if (i != selected && IsSoundPlaying(bank.music[i])) {
            StopSound(bank.music[i]);  // stop every track except the selected one
        }
    }
    if (selected < 0 || selected >= count) return;

    const Sound& track = bank.music[selected];
    SetSoundVolume(track, volume);
    if (!IsSoundPlaying(track)) {
        PlaySound(track);  // it has ended - start it again
    }
}
