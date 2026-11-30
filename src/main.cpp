// main.cpp - game screens and the main loop.
//
// Build (in the MSYS2 UCRT64 window):
//   g++ -std=c++20 main.cpp speech.cpp -o trivia $(pkg-config --cflags --libs raylib)
// (the other files are .hpp headers, they are included automatically via #include)

#include "raylib.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <random>
#include <string>
#include <vector>

#include "audio.hpp"
#include "questions.hpp"
#include "save.hpp"
#include "speech.hpp"
#include "strings.hpp"
#include "ui.hpp"

// Replace with your own name - it is shown on the "About" screen.
constexpr const char* AUTHOR_NAME = "Your Name";

// Game version. Changes with every big update (see CHANGELOG.md).
constexpr const char* GAME_VERSION = "3.1.0";

constexpr const char* WINDOW_TITLE = "Programming Trivia";

// Durations of the question phases (in seconds).
constexpr float INTRO_TIME = 0.75f;           // the question and answers fly in
constexpr float REVEAL_CORRECT_TIME = 1.15f;  // showing the correct answer
constexpr float REVEAL_WRONG_TIME = 2.0f;     // showing the mistake before the game ends
constexpr float LEAVE_TIME = 0.5f;            // the question flies away

// While a text is being read aloud the music is turned down to this fraction.
constexpr float MUSIC_DUCK_LEVEL = 0.3f;

// ---------------------------------------------------------------------------
// Data types
// ---------------------------------------------------------------------------

// Which screen is open.
enum class Screen { Menu, Playing, Settings, Shop, About };

// Phases of the game inside the Playing screen.
enum class State {
    Intro,     // the question flies onto the screen (clicks are ignored)
    Asking,    // waiting for the player's answer
    Reveal,    // showing whether the answer was right
    Leaving,   // the question flies away after a correct answer (clicks are ignored)
    Finished   // the game is over
};

// The data of one game. The game lasts while the player answers correctly;
// the first mistake ends it.
struct Game {
    Question current;                  // the current question
    int streak = 0;                    // correct answers in a row
    int selected = -1;                 // the answer chosen by the player (-1 = none yet)
    State state = State::Intro;
    float timer = 0.0f;                // seconds the current phase has lasted
    bool lost = false;                 // true: the player made a mistake; false: questions ran out
    bool newRecord = false;            // was the streak record beaten
};

// The whole state of the application in one place. Every screen gets a reference to App.
struct App {
    Font font{};
    SaveData save;
    SoundBank sounds;
    std::mt19937 rng{std::random_device{}()};
    std::array<std::vector<Question>, LANG_COUNT> banks;  // question packs for every language
    Deck deck;                         // the questions not yet used in the current game
    Game game;
    Screen screen = Screen::Menu;
    float screenTime = 0.0f;           // seconds the current screen has been open
    bool quit = false;

    // Effects.
    std::vector<Particle> particles;
    float flashAlpha = 0.0f;           // brightness of the colored screen flash
    Color flashColor = WHITE;
    float shakeTimer = 0.0f;           // how long to keep shaking the screen
    float popupTimer = 0.0f;           // how long to keep showing "+10 coins!"
    float streakPop = 0.0f;            // the "bounce" of the streak counter
    std::string toast;                 // a short message at the bottom of the screen
    float toastTimer = 0.0f;
    bool sfxDragged = false;           // is the player dragging the sound volume slider

    // Text-to-speech.
    bool speaking = false;             // a text is being read right now
    bool speechWarned = false;         // a speech error was already shown in this session
    float musicDuck = 1.0f;            // music volume multiplier (1 = normal, lowered while speaking)
};

// ---------------------------------------------------------------------------
// Small helpers
// ---------------------------------------------------------------------------

// A text of the current language: T(app, Str::BACK).
const char* T(const App& app, Str key) { return Tr(app.save.lang, key); }

void PlaySfx(App& app, const Sound& sound) {
    PlayEffect(app.sounds, sound, app.save.sfxVolume);
}

void PlayClick(App& app) {
    PlaySfx(app, app.sounds.click);
}

void ShowToast(App& app, const std::string& text) {
    app.toast = text;
    app.toastTimer = 2.0f;
}

// Switches the screen and starts its entrance animation.
void SetScreen(App& app, Screen screen) {
    app.screen = screen;
    app.screenTime = 0.0f;
    UiResetAnimations();  // the buttons of the new screen slide in again
    SpeechStop();         // nothing should keep talking on another screen
    while (GetCharPressed() > 0) {}  // drop stale key presses
}

void SetState(Game& game, State state) {
    game.state = state;
    game.timer = 0.0f;
}

// Turns fullscreen on or off (without changing the monitor resolution).
void ApplyDisplayMode(bool fullscreen) {
    const bool isFullscreen = IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE);
    if (fullscreen != isFullscreen) {
        ToggleBorderlessWindowed();
    }
}

// The next language in the cycle Russian -> Ukrainian -> English -> Russian.
Lang NextLang(Lang lang) {
    return static_cast<Lang>((static_cast<int>(lang) + 1) % LANG_COUNT);
}

// Names of shop items in the current language. The Str keys for them are consecutive.
const char* StyleName(const App& app, int index) {
    return T(app, static_cast<Str>(static_cast<int>(Str::STYLE_NAME_0) + index));
}
const char* MusicName(const App& app, int index) {
    return T(app, static_cast<Str>(static_cast<int>(Str::MUSIC_NAME_0) + index));
}

// ---------------------------------------------------------------------------
// Reading questions aloud
// ---------------------------------------------------------------------------

// The text that is read for a question: the question itself and the numbered answers.
std::string SpeechTextFor(const Question& q) {
    std::string text = q.text + "\n";
    for (std::size_t i = 0; i < q.answers.size(); ++i) {
        text += std::to_string(i + 1) + ". " + q.answers[i] + ".\n";
    }
    return text;
}

void SpeakQuestion(App& app) {
    SpeechSpeak(SpeechTextFor(app.game.current), LangCode(app.save.lang));
}

// Called every frame: tracks whether speech is playing, lowers the music while it plays
// and reports speech errors (only once per session, so the player is not nagged).
void UpdateSpeech(App& app, float dt) {
    app.speaking = SpeechIsSpeaking();
    const float target = app.speaking ? MUSIC_DUCK_LEVEL : 1.0f;
    app.musicDuck += (target - app.musicDuck) * std::min(1.0f, dt * 6.0f);

    const SpeechError error = SpeechTakeError();
    if (error != SpeechError::None && !app.speechWarned) {
        app.speechWarned = true;
        ShowToast(app, T(app, error == SpeechError::NoVoice ? Str::SPEECH_NO_VOICE : Str::SPEECH_FAILED));
    }
}

// ---------------------------------------------------------------------------
// Game flow
// ---------------------------------------------------------------------------

// If the streak beat the record - remember it.
void CommitRun(App& app) {
    if (app.game.streak > app.save.bestStreak) {
        app.save.bestStreak = app.game.streak;
        app.game.newRecord = true;
        SaveGame(app.save);
    }
}

// End of the game: lost = true if the player made a mistake.
void FinishGame(App& app, bool lost) {
    Game& g = app.game;
    g.lost = lost;
    CommitRun(app);
    SetState(g, State::Finished);
    SpeechStop();
    PlaySfx(app, lost ? app.sounds.lose : app.sounds.correct);
    SaveGame(app.save);
}

// Prepares the next question. If the deck is empty, the player has answered everything.
void PrepareNext(App& app) {
    Game& g = app.game;
    g.selected = -1;
    if (!DrawFromDeck(app.deck, g.streak, app.rng, g.current)) {
        FinishGame(app, false);
        return;
    }
    SetState(g, State::Intro);
    PlaySfx(app, app.sounds.whoosh);
    if (app.save.voice) SpeakQuestion(app);
}

// Starts a new game in the current language.
void StartGame(App& app) {
    app.game = Game{};
    app.deck = MakeDeck(app.banks[static_cast<std::size_t>(app.save.lang)], app.rng);
    SetScreen(app, Screen::Playing);
    PrepareNext(app);
}

// The player chose answer number `index`. Check it, give rewards, start effects.
void AnswerQuestion(App& app, int index, Rectangle buttonRect) {
    Game& g = app.game;
    const Vector2 center{buttonRect.x + buttonRect.width / 2.0f, buttonRect.y + buttonRect.height / 2.0f};

    g.selected = index;
    SetState(g, State::Reveal);
    SpeechStop();  // the player has decided - stop reading

    if (index == g.current.correct) {
        ++g.streak;
        app.streakPop = 1.0f;
        PlaySfx(app, app.sounds.correct);
        if (app.save.effects) {
            SpawnConfetti(app.particles, center);
            app.flashColor = Color{0, 255, 120, 255};
            app.flashAlpha = 0.25f;
        }

        // Every CORRECT_PER_REWARD correct answers - coins.
        ++app.save.correctProgress;
        if (app.save.correctProgress >= CORRECT_PER_REWARD) {
            app.save.correctProgress = 0;
            app.save.coins += COINS_PER_REWARD;
            app.popupTimer = 2.5f;
            PlaySfx(app, app.sounds.coin);
            if (app.save.effects) {
                SpawnCoinBurst(app.particles, Vector2{SCREEN_WIDTH / 2.0f, 50.0f});
            }
        }
    } else {
        g.lost = true;  // the first mistake = defeat
        PlaySfx(app, app.sounds.wrong);
        if (app.save.effects) {
            SpawnSparks(app.particles, center);
            app.flashColor = Color{255, 50, 70, 255};
            app.flashAlpha = 0.3f;
            app.shakeTimer = 0.45f;
        }
    }

    SaveGame(app.save);  // save the progress after every answer
}

// Tries to buy an item. `owned` is the "bought" flag of that item.
bool TryBuy(App& app, bool& owned, int price, const std::string& name) {
    if (app.save.coins < price) {
        PlaySfx(app, app.sounds.wrong);
        ShowToast(app, T(app, Str::NOT_ENOUGH));
        return false;
    }
    app.save.coins -= price;
    owned = true;
    PlaySfx(app, app.sounds.buy);
    if (app.save.effects) {
        SpawnCoinBurst(app.particles, Vector2{SCREEN_WIDTH / 2.0f, 330.0f});
    }
    ShowToast(app, TextFormat(T(app, Str::BOUGHT_FMT), name.c_str()));
    return true;
}

// The caption of a shop row.
std::string ItemLabel(const App& app, const char* name, bool owned, bool selected, int price) {
    if (selected) return std::string(name) + " " + T(app, Str::ITEM_SELECTED);
    if (owned) return std::string(name) + " " + T(app, Str::ITEM_SELECT);
    return std::string(name) + " — " + std::to_string(price) + " " + T(app, Str::COINS_WORD);
}

// The "Back" button at the bottom of the screen. Also triggered by the Esc key.
bool BackPressed(App& app) {
    const Rectangle rect{40.0f, 640.0f, 200.0f, 52.0f};
    const bool clicked = UiButton(app.font, app.save.selectedStyle, rect, T(app, Str::BACK));
    return clicked || IsKeyPressed(KEY_ESCAPE);
}

void GoToMenu(App& app) {
    PlayClick(app);
    SaveGame(app.save);
    SetScreen(app, Screen::Menu);
}

// Coins at the top right and 5 dots showing the progress towards the next reward.
void DrawCoinHud(const App& app) {
    const std::string text = TextFormat(T(app, Str::COINS_FMT), app.save.coins);
    const float width = MeasureTextEx(app.font, text.c_str(), 28.0f, 1.0f).x;
    DrawTextEx(app.font, text.c_str(), Vector2{SCREEN_WIDTH - 40.0f - width, 20.0f}, 28.0f, 1.0f, GOLD);

    for (int i = 0; i < CORRECT_PER_REWARD; ++i) {
        const float cx = SCREEN_WIDTH - 47.0f - static_cast<float>(CORRECT_PER_REWARD - 1 - i) * 22.0f;
        const Color dot = (i < app.save.correctProgress) ? GOLD : Fade(WHITE, 0.2f);
        DrawCircleV(Vector2{cx, 66.0f}, 7.0f, dot);
    }

    const char* label = T(app, Str::UNTIL_REWARD);
    const float labelWidth = MeasureTextEx(app.font, label, 18.0f, 1.0f).x;
    const float firstDotX = SCREEN_WIDTH - 47.0f - static_cast<float>(CORRECT_PER_REWARD - 1) * 22.0f;
    DrawTextEx(app.font, label, Vector2{firstDotX - 17.0f - labelWidth, 56.0f}, 18.0f, 1.0f, MUTED_COLOR);
}

// Streak and record at the top left. The number "bounces" after a correct answer.
void DrawStreakHud(const App& app) {
    const float size = 32.0f * (1.0f + 0.45f * app.streakPop);
    DrawTextEx(app.font, TextFormat(T(app, Str::STREAK_FMT), app.game.streak),
               Vector2{40.0f, 20.0f - (size - 32.0f) / 2.0f}, size, 1.0f, GOLD);
    DrawTextEx(app.font, TextFormat(T(app, Str::RECORD_FMT), app.save.bestStreak), Vector2{40.0f, 62.0f}, 20.0f,
               1.0f, MUTED_COLOR);
}

// ---------------------------------------------------------------------------
// Screens. Every function both handles input and draws (this is how "immediate mode"
// interfaces work: a button draws itself and reports a click).
// ---------------------------------------------------------------------------

void ScreenMenu(App& app) {
    const Font& font = app.font;
    const float t = static_cast<float>(GetTime());
    const float cx = SCREEN_WIDTH / 2.0f;
    DrawCoinHud(app);

    // A quick language switch in the top left corner (Russian -> Ukrainian -> English).
    if (UiButton(font, app.save.selectedStyle, Rectangle{40.0f, 20.0f, 190.0f, 46.0f},
                 LangNativeName(app.save.lang), {.fontSize = 24.0f})) {
        app.save.lang = NextLang(app.save.lang);
        PlayClick(app);
        SaveGame(app.save);
    }

    // The title flies in from above and then slightly "breathes".
    const float titleIn = EaseOutBack(Clamp01(app.screenTime / 0.6f));
    DrawTextCenteredX(font, WINDOW_TITLE, cx, 70.0f + 6.0f * std::sin(t * 2.0f) - (1.0f - titleIn) * 90.0f, 78.0f,
                      Fade(WHITE, Clamp01(app.screenTime / 0.4f)));
    const int total = static_cast<int>(app.banks[static_cast<std::size_t>(app.save.lang)].size());
    DrawTextCenteredX(font, TextFormat(T(app, Str::MENU_SUBTITLE_FMT), total), cx, 168.0f, 26.0f,
                      Fade(MUTED_COLOR, Clamp01((app.screenTime - 0.2f) / 0.4f)));
    if (app.save.bestStreak > 0) {
        DrawTextCenteredX(font, TextFormat(T(app, Str::MENU_BEST_FMT), app.save.bestStreak), cx, 204.0f, 24.0f,
                          Fade(GOLD, Clamp01((app.screenTime - 0.3f) / 0.4f)));
    }

    const Str labels[] = {Str::MENU_PLAY, Str::MENU_SHOP, Str::MENU_SETTINGS, Str::MENU_ABOUT, Str::MENU_QUIT};
    for (int i = 0; i < 5; ++i) {
        const Rectangle rect{430.0f, 250.0f + static_cast<float>(i) * 76.0f, 420.0f, 60.0f};
        if (UiButton(font, app.save.selectedStyle, rect, T(app, labels[i]))) {
            PlayClick(app);
            switch (i) {
                case 0: StartGame(app); break;
                case 1: SetScreen(app, Screen::Shop); break;
                case 2: SetScreen(app, Screen::Settings); break;
                case 3: SetScreen(app, Screen::About); break;
                default: app.quit = true; break;
            }
        }
    }
}

void ScreenSettings(App& app) {
    SaveData& s = app.save;
    const Font& font = app.font;
    const float cx = SCREEN_WIDTH / 2.0f;

    DrawTextCenteredX(font, T(app, Str::SETTINGS_TITLE), cx, 24.0f, 52.0f, WHITE);

    // Music volume.
    DrawTextEx(font, TextFormat(T(app, Str::MUSIC_VOLUME_FMT), static_cast<int>(s.musicVolume * 100.0f + 0.5f)),
               Vector2{290.0f, 96.0f}, 28.0f, 1.0f, WHITE);
    UiSlider(Rectangle{290.0f, 148.0f, 700.0f, 10.0f}, s.musicVolume);

    // Sound effects volume. After the slider is released we play a sample sound.
    DrawTextEx(font, TextFormat(T(app, Str::SFX_VOLUME_FMT), static_cast<int>(s.sfxVolume * 100.0f + 0.5f)),
               Vector2{290.0f, 184.0f}, 28.0f, 1.0f, WHITE);
    if (UiSlider(Rectangle{290.0f, 236.0f, 700.0f, 10.0f}, s.sfxVolume)) {
        app.sfxDragged = true;
    }
    if (app.sfxDragged && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
        app.sfxDragged = false;
        PlaySfx(app, app.sounds.correct);
    }

    const float buttonX = 290.0f;
    const float buttonW = 700.0f;
    const float buttonH = 58.0f;
    float y = 282.0f;
    const float step = 72.0f;

    // Effects switch.
    const std::string effectsLabel = std::string(T(app, Str::EFFECTS_LABEL)) + T(app, s.effects ? Str::ON : Str::OFF);
    if (UiButton(font, s.selectedStyle, Rectangle{buttonX, y, buttonW, buttonH}, effectsLabel)) {
        s.effects = !s.effects;
        PlayClick(app);
    }
    y += step;

    // Switch: fullscreen or window.
    const std::string displayLabel = std::string(T(app, Str::DISPLAY_LABEL)) +
                                     T(app, s.fullscreen ? Str::FULLSCREEN : Str::WINDOWED) + "  (F11)";
    if (UiButton(font, s.selectedStyle, Rectangle{buttonX, y, buttonW, buttonH}, displayLabel)) {
        s.fullscreen = !s.fullscreen;
        ApplyDisplayMode(s.fullscreen);
        PlayClick(app);
        SaveGame(s);
    }
    y += step;

    // Language: cycles Russian -> Ukrainian -> English.
    const std::string languageLabel = std::string(T(app, Str::LANGUAGE_LABEL)) + LangNativeName(s.lang);
    if (UiButton(font, s.selectedStyle, Rectangle{buttonX, y, buttonW, buttonH}, languageLabel)) {
        s.lang = NextLang(s.lang);
        PlayClick(app);
        SaveGame(s);
    }
    y += step;

    // Reading questions aloud. When it is switched on we say a short test phrase.
    const std::string voiceLabel = std::string(T(app, Str::VOICE_LABEL)) + T(app, s.voice ? Str::ON : Str::OFF);
    if (UiButton(font, s.selectedStyle, Rectangle{buttonX, y, buttonW, buttonH}, voiceLabel)) {
        s.voice = !s.voice;
        PlayClick(app);
        if (s.voice) {
            SpeechSpeak(WINDOW_TITLE, LangCode(s.lang));
        } else {
            SpeechStop();
        }
        SaveGame(s);
    }

    if (BackPressed(app)) GoToMenu(app);
}

void ScreenShop(App& app) {
    SaveData& s = app.save;
    const Font& font = app.font;

    DrawTextCenteredX(font, T(app, Str::SHOP_TITLE), SCREEN_WIDTH / 2.0f, 24.0f, 52.0f, WHITE);
    DrawCoinHud(app);
    DrawTextEx(font, T(app, Str::SHOP_BUTTONS), Vector2{80.0f, 120.0f}, 30.0f, 1.0f, GOLD);
    DrawTextEx(font, T(app, Str::SHOP_MUSIC), Vector2{680.0f, 120.0f}, 30.0f, 1.0f, GOLD);

    // Left column: button designs. Every row is drawn in the design it sells,
    // so the player can see what is being bought.
    for (int i = 0; i < STYLE_COUNT; ++i) {
        const std::size_t idx = static_cast<std::size_t>(i);
        const Rectangle rect{80.0f, 175.0f + static_cast<float>(i) * 84.0f, 520.0f, 66.0f};
        const bool owned = s.ownedStyles[idx];
        const bool selected = (s.selectedStyle == i);
        ButtonOpts opts;
        opts.state = selected ? ButtonState::Correct : (owned ? ButtonState::Normal : ButtonState::Dim);
        opts.fontSize = 24.0f;

        if (UiButton(font, i, rect, ItemLabel(app, StyleName(app, i), owned, selected, STYLE_PRICES[idx]), opts)) {
            if (owned) {
                s.selectedStyle = i;
                PlayClick(app);
                SaveGame(s);
            } else if (TryBuy(app, s.ownedStyles[idx], STYLE_PRICES[idx], StyleName(app, i))) {
                s.selectedStyle = i;  // bought - select it right away
                SaveGame(s);
            }
        }
    }

    // Right column: music.
    for (int i = 0; i < MUSIC_COUNT; ++i) {
        const std::size_t idx = static_cast<std::size_t>(i);
        const Rectangle rect{680.0f, 175.0f + static_cast<float>(i) * 84.0f, 520.0f, 66.0f};
        const bool owned = s.ownedMusic[idx];
        const bool selected = (s.selectedMusic == i);
        ButtonOpts opts;
        opts.state = selected ? ButtonState::Correct : (owned ? ButtonState::Normal : ButtonState::Dim);
        opts.fontSize = 24.0f;

        if (UiButton(font, s.selectedStyle, rect, ItemLabel(app, MusicName(app, i), owned, selected, MUSIC_PRICES[idx]),
                     opts)) {
            if (owned) {
                s.selectedMusic = i;  // the music switches by itself in the main loop
                PlayClick(app);
                SaveGame(s);
            } else if (TryBuy(app, s.ownedMusic[idx], MUSIC_PRICES[idx], MusicName(app, i))) {
                s.selectedMusic = i;
                SaveGame(s);
            }
        }
    }

    DrawTextCenteredX(font, TextFormat(T(app, Str::SHOP_INFO_FMT), CORRECT_PER_REWARD, COINS_PER_REWARD),
                      SCREEN_WIDTH / 2.0f, 590.0f, 24.0f, MUTED_COLOR);

    if (BackPressed(app)) GoToMenu(app);
}

void ScreenAbout(App& app) {
    const Font& font = app.font;
    const float cx = SCREEN_WIDTH / 2.0f;

    DrawTextCenteredX(font, T(app, Str::ABOUT_TITLE), cx, 28.0f, 52.0f, WHITE);
    DrawTextCenteredX(font, TextFormat(T(app, Str::AUTHOR_FMT), AUTHOR_NAME), cx, 140.0f, 38.0f, GOLD);

    DrawParagraph(font, T(app, Str::ABOUT_TEXT_1), 190.0f, 225.0f, 900.0f, 30.0f, WHITE, true);
    DrawParagraph(font, T(app, Str::ABOUT_TEXT_2), 190.0f, 335.0f, 900.0f, 30.0f, WHITE, true);
    DrawTextCenteredX(font, T(app, Str::ABOUT_CREDITS), cx, 520.0f, 22.0f, MUTED_COLOR);
    DrawTextCenteredX(font, TextFormat(T(app, Str::VERSION_FMT), GAME_VERSION), cx, 556.0f, 24.0f, MUTED_COLOR);

    if (BackPressed(app)) GoToMenu(app);
}

// --- Game screen: the end of the game ---
void DrawFinished(App& app) {
    Game& g = app.game;
    const Font& font = app.font;
    const int style = app.save.selectedStyle;
    const float cx = SCREEN_WIDTH / 2.0f;
    const float t = g.timer;

    // The title "falls" from above and fades in.
    const char* title = T(app, g.lost ? Str::GAME_OVER : Str::ALL_DONE);
    DrawTextCenteredX(font, title, cx, 50.0f - (1.0f - EaseOutCubic(t / 0.6f)) * 100.0f, 62.0f,
                      Fade(GOLD, Clamp01(t / 0.4f)));

    if (g.lost) {
        // Show the question and the correct answer so the player learns something new.
        const float a = Clamp01((t - 0.35f) / 0.4f);
        DrawTextCenteredX(font, T(app, Str::MISTAKE_IN), cx, 150.0f, 26.0f, Fade(MUTED_COLOR, a));
        DrawParagraph(font, g.current.text, 190.0f, 188.0f, 900.0f, 28.0f, Fade(WHITE, a), true, 3);
        const std::string& correctAnswer = g.current.answers[static_cast<std::size_t>(g.current.correct)];
        DrawParagraph(font, TextFormat(T(app, Str::CORRECT_ANSWER_FMT), correctAnswer.c_str()), 190.0f, 306.0f,
                      900.0f, 28.0f, Fade(GOOD_COLOR, a), true, 2);
    }

    // The streak number "counts up" from zero to the result.
    const float streakY = g.lost ? 400.0f : 250.0f;
    const int shown = static_cast<int>(std::round(static_cast<float>(g.streak) * EaseOutCubic((t - 0.6f) / 1.0f)));
    DrawTextCenteredX(font, TextFormat(T(app, Str::STREAK_FMT), shown), cx, streakY, 48.0f,
                      Fade(WHITE, Clamp01((t - 0.5f) / 0.3f)));

    const float recordAlpha = Clamp01((t - 1.4f) / 0.4f);
    if (g.newRecord) {
        DrawTextCenteredX(font, T(app, Str::NEW_RECORD), cx, streakY + 58.0f, 28.0f + 3.0f * std::sin(t * 6.0f),
                          Fade(GOLD, recordAlpha));
    } else {
        DrawTextCenteredX(font, TextFormat(T(app, Str::RECORD_FMT), app.save.bestStreak), cx, streakY + 58.0f, 24.0f,
                          Fade(MUTED_COLOR, recordAlpha));
    }

    if (UiButton(font, style, Rectangle{cx - 210.0f, 520.0f, 420.0f, 56.0f}, T(app, Str::PLAY_AGAIN))) {
        PlayClick(app);
        StartGame(app);
        return;  // app.game was recreated - `g` must not be used any more
    }
    if (UiButton(font, style, Rectangle{cx - 210.0f, 592.0f, 420.0f, 56.0f}, T(app, Str::TO_MENU))) {
        GoToMenu(app);
    }
}

// --- Game screen: a question with answers ---
void DrawQuestion(App& app) {
    Game& g = app.game;
    const Font& font = app.font;
    const int style = app.save.selectedStyle;
    const Question& q = g.current;

    // Offsets and transparency of the question and of each answer depend on the phase.
    float qOff = 0.0f;
    float qAlpha = 1.0f;
    std::array<float, 4> off = {0.0f, 0.0f, 0.0f, 0.0f};
    std::array<float, 4> alp = {1.0f, 1.0f, 1.0f, 1.0f};

    if (g.state == State::Intro) {  // everything flies in from the right, answers one by one
        const float tq = Clamp01(g.timer / 0.45f);
        qOff = (1.0f - EaseOutCubic(tq)) * 900.0f;
        qAlpha = tq;
        for (int i = 0; i < 4; ++i) {
            const float ti = Clamp01((g.timer - 0.08f * static_cast<float>(i)) / 0.45f);
            off[static_cast<std::size_t>(i)] = (1.0f - EaseOutCubic(ti)) * 1000.0f;
            alp[static_cast<std::size_t>(i)] = Clamp01(ti * 1.5f);
        }
    } else if (g.state == State::Leaving) {  // everything flies away to the left
        const float tq = Clamp01(g.timer / 0.35f);
        qOff = -EaseInCubic(tq) * 900.0f;
        qAlpha = 1.0f - tq;
        for (int i = 0; i < 4; ++i) {
            const float ti = Clamp01((g.timer - 0.04f * static_cast<float>(i)) / 0.35f);
            off[static_cast<std::size_t>(i)] = -EaseInCubic(ti) * 1000.0f;
            alp[static_cast<std::size_t>(i)] = 1.0f - ti;
        }
    }

    // The question on a dark backdrop.
    DrawTextEx(font, TextFormat(T(app, Str::QUESTION_FMT), g.streak + 1), Vector2{140.0f + qOff, 80.0f}, 24.0f, 1.0f,
               Fade(MUTED_COLOR, qAlpha));
    DrawPanel(Rectangle{120.0f + qOff, 112.0f, 1040.0f, 196.0f}, qAlpha);
    DrawParagraph(font, q.text, 150.0f + qOff, 130.0f, 980.0f, 38.0f, Fade(WHITE, qAlpha), false, 3);

    // The "read aloud" button (a speaker icon) next to the question; the R key does the same.
    const bool canRead = (g.state == State::Intro || g.state == State::Asking || g.state == State::Reveal);
    ButtonOpts speakerOpts;
    speakerOpts.id = 200;
    speakerOpts.entrance = false;
    speakerOpts.clickable = (g.state == State::Asking);
    speakerOpts.alpha = qAlpha;
    speakerOpts.offsetX = qOff;
    speakerOpts.state = app.speaking ? ButtonState::Correct : ButtonState::Normal;
    const Rectangle speakerRect{1180.0f, 120.0f, 64.0f, 64.0f};
    const bool speakerClicked = UiButton(font, style, speakerRect, "", speakerOpts);
    const int waves = app.speaking ? 1 + static_cast<int>(GetTime() * 4.0) % 3 : 2;
    DrawSpeakerIcon(Vector2{speakerRect.x + 32.0f + qOff - 3.0f, speakerRect.y + 32.0f}, 1.2f,
                    Fade(style == STYLE_NEON ? WHITE : BLACK, qAlpha), waves);
    if (canRead && (speakerClicked || IsKeyPressed(KEY_R))) {
        SpeakQuestion(app);
    }

    // Four answer buttons in a 2x2 grid.
    const bool asking = (g.state == State::Asking);
    bool answered = false;
    for (int i = 0; i < 4; ++i) {
        const std::size_t idx = static_cast<std::size_t>(i);
        const Rectangle rect{(i % 2 == 0) ? 140.0f : 650.0f, 340.0f + static_cast<float>(i / 2) * 120.0f,
                             490.0f, 100.0f};

        ButtonOpts opts;
        opts.centered = false;
        opts.fontSize = 30.0f;
        opts.entrance = false;  // they slide in with their own animation, not the standard one
        opts.id = 100 + i;
        opts.clickable = asking;
        opts.alpha = alp[idx];
        opts.offsetX = off[idx];

        if (g.state == State::Reveal) {
            if (i == q.correct) {
                opts.state = ButtonState::Correct;
                // The correct answer "pulses".
                opts.scale = 1.0f + 0.07f * std::sin(g.timer * 14.0f) * std::exp(-g.timer * 2.5f);
            } else if (i == g.selected) {
                opts.state = ButtonState::Wrong;
                // The wrong answer "shakes".
                opts.offsetX += std::sin(g.timer * 60.0f) * 14.0f * std::exp(-g.timer * 4.0f);
            } else {
                opts.state = ButtonState::Dim;
            }
        } else if (g.state == State::Leaving && i == q.correct) {
            opts.state = ButtonState::Correct;
        } else if (g.state == State::Leaving && i != q.correct) {
            opts.state = ButtonState::Dim;
        }

        const std::string label = std::to_string(i + 1) + ". " + q.answers[idx];
        const bool clicked = UiButton(font, style, rect, label, opts);
        if (asking && !answered && (clicked || IsKeyPressed(KEY_ONE + i))) {  // a click or keys 1..4
            answered = true;
            AnswerQuestion(app, i, rect);
        }
    }

    // The result caption "pops out" with a slight spring.
    if (g.state == State::Reveal) {
        const float pop = EaseOutBack(g.timer / 0.35f);
        const float size = std::max(1.0f, 38.0f * pop);  // at the first frame pop = 0, and size 0 is not wanted
        const bool correct = (g.selected == q.correct);
        DrawTextCenteredX(font, T(app, correct ? Str::RIGHT : Str::WRONG_END), SCREEN_WIDTH / 2.0f,
                          596.0f - (size - 38.0f) / 2.0f, size, correct ? GOOD_COLOR : BAD_COLOR);
    }

    const char* hint = asking ? T(app, Str::HINT_ASK) : (g.state == State::Reveal ? T(app, Str::HINT_REVEAL) : "");
    DrawTextCenteredX(font, hint, SCREEN_WIDTH / 2.0f, 678.0f, 20.0f, MUTED_COLOR);
}

void ScreenGame(App& app) {
    Game& g = app.game;
    g.timer += UiDelta();

    if (IsKeyPressed(KEY_ESCAPE)) {  // back to the menu at any moment
        CommitRun(app);
        GoToMenu(app);
        return;
    }

    // --- Update the phases ---
    switch (g.state) {
        case State::Intro:
            if (g.timer >= INTRO_TIME) SetState(g, State::Asking);
            break;
        case State::Reveal: {
            const float duration = g.lost ? REVEAL_WRONG_TIME : REVEAL_CORRECT_TIME;
            // The pause is skipped only with keys: a click could "fall through" into the next question.
            if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER)) g.timer = std::max(g.timer, duration);
            if (g.timer >= duration) {
                if (g.lost) {
                    FinishGame(app, true);  // a mistake = the end of the game
                } else {
                    SetState(g, State::Leaving);
                    PlaySfx(app, app.sounds.whoosh);
                }
            }
            break;
        }
        case State::Leaving:
            if (g.timer >= LEAVE_TIME) PrepareNext(app);
            break;
        default:
            break;
    }

    // --- Drawing ---
    DrawCoinHud(app);
    DrawStreakHud(app);

    if (g.state == State::Finished) {
        DrawFinished(app);
    } else {
        DrawQuestion(app);
    }
}

// ---------------------------------------------------------------------------
// Effects on top of the screens
// ---------------------------------------------------------------------------

void UpdateTimers(App& app, float dt) {
    app.screenTime += dt;
    app.flashAlpha = std::max(0.0f, app.flashAlpha - dt * 0.8f);
    app.shakeTimer = std::max(0.0f, app.shakeTimer - dt);
    app.popupTimer = std::max(0.0f, app.popupTimer - dt);
    app.toastTimer = std::max(0.0f, app.toastTimer - dt);
    app.streakPop = std::max(0.0f, app.streakPop - dt * 2.5f);
    UpdateParticles(app.particles, dt);
}

void DrawRewardPopup(const App& app) {
    if (app.popupTimer <= 0.0f) return;
    const float alpha = std::min(1.0f, app.popupTimer / 0.5f);
    const float rise = (2.5f - app.popupTimer) * 12.0f;  // drifts down and dissolves
    DrawTextCenteredX(app.font, TextFormat(T(app, Str::REWARD_FMT), COINS_PER_REWARD), SCREEN_WIDTH / 2.0f,
                      18.0f + rise, 40.0f, Fade(GOLD, alpha));
}

void DrawToast(const App& app) {
    if (app.toastTimer <= 0.0f) return;
    const float alpha = std::min(1.0f, app.toastTimer / 0.4f);
    const float slide = (1.0f - EaseOutCubic((2.0f - app.toastTimer) / 0.25f)) * 30.0f;  // slides up from below
    const Vector2 size = MeasureTextEx(app.font, app.toast.c_str(), 28.0f, 1.0f);
    const Rectangle box{SCREEN_WIDTH / 2.0f - size.x / 2.0f - 24.0f, 625.0f + slide, size.x + 48.0f, 54.0f};
    DrawRectangleRounded(box, 0.4f, 10, Fade(BLACK, 0.75f * alpha));
    DrawTextEx(app.font, app.toast.c_str(), Vector2{box.x + 24.0f, box.y + 12.0f}, 28.0f, 1.0f,
               Fade(WHITE, alpha));
}

// ---------------------------------------------------------------------------
// The main function
// ---------------------------------------------------------------------------
int main() {
    App app;
    app.save = LoadGame();
    for (int i = 0; i < LANG_COUNT; ++i) {
        app.banks[static_cast<std::size_t>(i)] = LoadQuestionBank(static_cast<Lang>(i));
    }

    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT);
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, WINDOW_TITLE);
    InitAudioDevice();
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);  // Esc no longer closes the window: we use it for "Back"
    SetWindowMinSize(640, 360);
    SetRandomSeed(static_cast<unsigned int>(app.rng()));  // so the confetti differs every time
    ApplyDisplayMode(app.save.fullscreen);

    app.font = LoadGameFont(64);
    app.sounds = CreateSoundBank();

    // A canvas of fixed size: we draw into it and then stretch it over the window.
    RenderTexture2D canvas = LoadRenderTexture(SCREEN_WIDTH, SCREEN_HEIGHT);
    SetTextureFilter(canvas.texture, TEXTURE_FILTER_BILINEAR);

    // The game loop: one pass = one frame.
    while (!app.quit && !WindowShouldClose()) {
        const float dt = UiDelta();

        // F11 toggles fullscreen from the keyboard.
        if (IsKeyPressed(KEY_F11)) {
            app.save.fullscreen = !app.save.fullscreen;
            ApplyDisplayMode(app.save.fullscreen);
            SaveGame(app.save);
        }

        UpdateTimers(app, dt);
        UpdateSpeech(app, dt);
        UpdateMusic(app.sounds, app.save.selectedMusic, app.save.musicVolume * app.musicDuck);

        // Work out how the canvas fits into the window (with black bars if the proportions differ)
        // and teach the mouse to convert screen coordinates into canvas coordinates.
        const float screenW = static_cast<float>(GetScreenWidth());
        const float screenH = static_cast<float>(GetScreenHeight());
        float scale = std::min(screenW / SCREEN_WIDTH, screenH / SCREEN_HEIGHT);
        if (scale <= 0.0f) scale = 1.0f;
        const float offsetX = (screenW - SCREEN_WIDTH * scale) / 2.0f;
        const float offsetY = (screenH - SCREEN_HEIGHT * scale) / 2.0f;
        SetMouseOffset(static_cast<int>(-offsetX), static_cast<int>(-offsetY));
        SetMouseScale(1.0f / scale, 1.0f / scale);

        // --- Draw everything into the canvas ---
        UiBeginFrame();
        BeginTextureMode(canvas);
        DrawBackground(static_cast<float>(GetTime()));

        // Screen shake: a camera with a random offset.
        Camera2D camera{};
        camera.zoom = 1.0f;
        if (app.shakeTimer > 0.0f) {
            const float strength = 12.0f * (app.shakeTimer / 0.45f);
            camera.offset = Vector2{RandomFloat(-1.0f, 1.0f) * strength, RandomFloat(-1.0f, 1.0f) * strength};
        }

        BeginMode2D(camera);
        switch (app.screen) {
            case Screen::Menu:     ScreenMenu(app);     break;
            case Screen::Playing:  ScreenGame(app);     break;
            case Screen::Settings: ScreenSettings(app); break;
            case Screen::Shop:     ScreenShop(app);     break;
            case Screen::About:    ScreenAbout(app);    break;
        }
        EndMode2D();

        DrawParticles(app.particles);
        if (app.flashAlpha > 0.0f) {
            DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(app.flashColor, app.flashAlpha));
        }
        DrawRewardPopup(app);
        DrawToast(app);

        // A new screen fades in smoothly from dark.
        const float fade = 1.0f - EaseOutCubic(app.screenTime / 0.3f);
        if (fade > 0.01f) {
            DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(Color{12, 14, 30, 255}, fade));
        }
        EndTextureMode();

        // Hover sound and the hand cursor over buttons.
        if (UiConsumeHoverStarted()) PlayEffect(app.sounds, app.sounds.hover, app.save.sfxVolume * 0.6f);
        SetMouseCursor(g_uiAnyHover ? MOUSE_CURSOR_POINTING_HAND : MOUSE_CURSOR_DEFAULT);

        // --- Put the canvas on the screen. The source height is negative: textures are stored upside down. ---
        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexturePro(canvas.texture,
                       Rectangle{0.0f, 0.0f, static_cast<float>(canvas.texture.width),
                                 -static_cast<float>(canvas.texture.height)},
                       Rectangle{offsetX, offsetY, SCREEN_WIDTH * scale, SCREEN_HEIGHT * scale},
                       Vector2{0.0f, 0.0f}, 0.0f, WHITE);
        EndDrawing();
    }

    // --- A clean shutdown ---
    SpeechStop();
    SaveGame(app.save);
    DestroySoundBank(app.sounds);
    UnloadRenderTexture(canvas);
    UnloadFont(app.font);
    CloseAudioDevice();
    CloseWindow();
    return 0;
}
