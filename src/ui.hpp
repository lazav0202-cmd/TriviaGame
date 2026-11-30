// ui.hpp - user interface helpers: embedded font, text layout, animated buttons
// (4 designs), slider, background, particles and easing functions.

#pragma once

#include "font_data.hpp"
#include "raylib.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

// Virtual resolution of the game. Everything is drawn onto a 1280x720 "canvas" which is
// then scaled to the real window (see main.cpp), so these coordinates are the same in a
// window and in fullscreen mode.
constexpr int SCREEN_WIDTH = 1280;
constexpr int SCREEN_HEIGHT = 720;

constexpr Color MUTED_COLOR = {170, 175, 200, 255};  // secondary text
constexpr Color GOOD_COLOR = {120, 230, 160, 255};   // "good"
constexpr Color BAD_COLOR = {255, 130, 140, 255};    // "bad"

// ---------------------------------------------------------------------------
// Animation math
// ---------------------------------------------------------------------------

// Clamps a number to the range [0, 1].
inline float Clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }

// Linear interpolation: t=0 gives a, t=1 gives b.
inline float LerpF(float a, float b, float t) { return a + (b - a) * t; }

// Easing functions turn uniform time t (0..1) into "lively" motion.
inline float EaseOutCubic(float t) {  // starts fast, brakes smoothly
    const float u = 1.0f - Clamp01(t);
    return 1.0f - u * u * u;
}
inline float EaseInCubic(float t) {  // starts slowly, accelerates
    t = Clamp01(t);
    return t * t * t;
}
inline float EaseOutBack(float t) {  // slightly overshoots the target and settles back
    t = Clamp01(t) - 1.0f;
    const float c1 = 1.70158f;
    const float c3 = c1 + 1.0f;
    return 1.0f + c3 * t * t * t + c1 * t * t;
}

// Frame time capped at 0.05 s so animations do not "jump" after a lag spike.
inline float UiDelta() { return std::min(GetFrameTime(), 0.05f); }

// ---------------------------------------------------------------------------
// Font and text
// ---------------------------------------------------------------------------

// Loads the game font. The font (Inter Medium, SIL Open Font License) is embedded in the
// program (font_data.hpp), so the game looks the same on every computer and needs no
// external files. It contains Latin, Cyrillic (including the Ukrainian letters) and
// common punctuation.
inline Font LoadGameFont(int size) {
    std::vector<int> codepoints;
    for (int c = 0x20; c <= 0x7E; ++c) codepoints.push_back(c);    // Basic Latin
    for (int c = 0xA0; c <= 0xFF; ++c) codepoints.push_back(c);    // Latin-1 (accents, quotes)
    for (int c = 0x0400; c <= 0x04FF; ++c) codepoints.push_back(c);  // Cyrillic
    for (int c : {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x201E, 0x2022, 0x2026,
                  0x2116}) {  // dashes, curly quotes, bullet, ellipsis, numero sign
        codepoints.push_back(c);
    }

    Font font = LoadFontFromMemory(".ttf", FONT_DATA, FONT_DATA_SIZE, size, codepoints.data(),
                                   static_cast<int>(codepoints.size()));
    if (font.texture.id == 0) {
        TraceLog(LOG_WARNING, "Embedded font failed to load, using the raylib default font.");
        return GetFontDefault();
    }
    SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);  // smooth glyphs when scaled
    return font;
}

// Random float between lo and hi.
inline float RandomFloat(float lo, float hi) {
    return lo + (hi - lo) * static_cast<float>(GetRandomValue(0, 10000)) / 10000.0f;
}

// Text centered horizontally around centerX.
inline void DrawTextCenteredX(const Font& font, const std::string& text, float centerX, float y,
                              float size, Color color) {
    const Vector2 measured = MeasureTextEx(font, text.c_str(), size, 1.0f);
    DrawTextEx(font, text.c_str(), Vector2{centerX - measured.x / 2.0f, y}, size, 1.0f, color);
}

// Splits text into lines at word boundaries so every line fits into maxWidth.
inline std::vector<std::string> WrapLines(const Font& font, const std::string& text, float size,
                                          float maxWidth) {
    std::vector<std::string> lines;
    std::istringstream words(text);  // reads the text word by word
    std::string word;
    std::string line;
    while (words >> word) {
        const std::string candidate = line.empty() ? word : line + " " + word;
        // If the line with the new word no longer fits, store what we have so far.
        if (!line.empty() && MeasureTextEx(font, candidate.c_str(), size, 1.0f).x > maxWidth) {
            lines.push_back(line);
            line = word;
        } else {
            line = candidate;
        }
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

// Like WrapLines, but shrinks the font size (size is modified!) until the text fits into
// maxLines lines. This keeps long texts inside their frames.
inline std::vector<std::string> FitLines(const Font& font, const std::string& text, float& size,
                                         float maxWidth, std::size_t maxLines, float minSize) {
    std::vector<std::string> lines = WrapLines(font, text, size, maxWidth);
    while (size > minSize) {
        float widest = 0.0f;
        for (const std::string& l : lines) {
            widest = std::max(widest, MeasureTextEx(font, l.c_str(), size, 1.0f).x);
        }
        if (lines.size() <= maxLines && widest <= maxWidth) break;
        size *= 0.92f;
        lines = WrapLines(font, text, size, maxWidth);
    }
    return lines;
}

// A paragraph with word wrapping. maxLines > 0 enables automatic font shrinking.
// Returns the height the text occupied.
inline float DrawParagraph(const Font& font, const std::string& text, float x, float y,
                           float maxWidth, float size, Color color, bool centered = false,
                           std::size_t maxLines = 0) {
    const std::vector<std::string> lines = (maxLines > 0)
                                               ? FitLines(font, text, size, maxWidth, maxLines, 16.0f)
                                               : WrapLines(font, text, size, maxWidth);
    const float lineHeight = size * 1.3f;
    float cursorY = y;
    for (const std::string& line : lines) {
        float lineX = x;
        if (centered) {
            lineX = x + (maxWidth - MeasureTextEx(font, line.c_str(), size, 1.0f).x) / 2.0f;
        }
        DrawTextEx(font, line.c_str(), Vector2{lineX, cursorY}, size, 1.0f, color);
        cursorY += lineHeight;
    }
    return cursorY - y;
}

// ---------------------------------------------------------------------------
// Background and panels
// ---------------------------------------------------------------------------

// Dark gradient with slowly drifting translucent circles.
inline void DrawBackground(float time) {
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Color{34, 38, 72, 255},
                           Color{12, 14, 30, 255});
    for (int i = 0; i < 14; ++i) {
        const float fi = static_cast<float>(i);
        const float x = SCREEN_WIDTH * (0.5f + 0.47f * std::sin(time * 0.15f + fi * 1.7f));
        const float y = SCREEN_HEIGHT * (0.5f + 0.47f * std::cos(time * 0.12f + fi * 2.3f));
        const float radius = 30.0f + 14.0f * static_cast<float>(i % 4);
        DrawCircleV(Vector2{x, y}, radius, Fade(WHITE, 0.03f));
    }
}

// Dark translucent backdrop behind text.
inline void DrawPanel(Rectangle rect, float alpha = 1.0f) {
    DrawRectangleRounded(rect, 0.06f, 12, Fade(BLACK, 0.28f * alpha));
}

// A small speaker icon (used for the "read aloud" button). `waves` draws sound waves,
// which we animate while the question is being read.
inline void DrawSpeakerIcon(Vector2 center, float scale, Color color, int waves) {
    const float s = scale;
    // Speaker body: a small box and a triangle (cone).
    DrawRectangleRec(Rectangle{center.x - 12.0f * s, center.y - 5.0f * s, 8.0f * s, 10.0f * s}, color);
    DrawTriangle(Vector2{center.x - 4.0f * s, center.y - 5.0f * s},
                 Vector2{center.x - 4.0f * s, center.y + 5.0f * s},
                 Vector2{center.x + 6.0f * s, center.y + 13.0f * s}, color);
    DrawTriangle(Vector2{center.x - 4.0f * s, center.y - 5.0f * s},
                 Vector2{center.x + 6.0f * s, center.y + 13.0f * s},
                 Vector2{center.x + 6.0f * s, center.y - 13.0f * s}, color);
    // Sound waves: concentric arcs on the right.
    for (int i = 1; i <= waves; ++i) {
        const float r = (8.0f + 7.0f * static_cast<float>(i)) * s;
        DrawRing(Vector2{center.x + 4.0f * s, center.y}, r - 1.8f * s, r, -40.0f, 40.0f, 16, color);
    }
}

// ---------------------------------------------------------------------------
// Buttons
// ---------------------------------------------------------------------------

// Button designs. The numbers match the shop catalog (save.hpp).
enum ButtonStyle { STYLE_CLASSIC = 0, STYLE_ROUNDED = 1, STYLE_NEON = 2, STYLE_RETRO = 3 };

// The state of a button decides its color.
enum class ButtonState {
    Normal,   // normal (lights up on hover)
    Correct,  // green: the right answer or a selected item
    Wrong,    // red: a wrong answer
    Dim       // muted: unavailable or inactive
};

// Optional button settings. Example: UiButton(font, style, rect, "Text", {.fontSize = 22});
struct ButtonOpts {
    ButtonState state = ButtonState::Normal;
    bool centered = true;      // text centered or left-aligned
    float fontSize = 28.0f;
    bool clickable = true;     // false: only drawn, clicks are ignored
    int id = -1;               // -1: the button id is derived from its position
    float alpha = 1.0f;        // overall transparency (for fading out)
    bool entrance = true;      // play the entrance animation
    float offsetX = 0.0f;      // extra horizontal shift (shake, slide-out)
    float scale = 1.0f;        // extra scale (pulsing)
};

// Every button has "memory": the current phase of its animations. Stored by button id.
struct ButtonAnim {
    float hover = 0.0f;    // 0..1: how "hovered" the button is (smooth)
    float press = 0.0f;    // 0..1: how "pressed" the button is (smooth)
    float appear = 0.0f;   // 0..1: entrance progress
    float delay = 0.0f;    // entrance delay in seconds (buttons slide in one after another)
    float pulse = -1.0f;   // 0..1: expanding ring after a click, -1 = none
    bool wasHovered = false;
};

// inline variables: one instance for the whole program, they can live right in a .hpp.
inline std::unordered_map<int, ButtonAnim> g_buttonAnims;
inline bool g_uiHoverStarted = false;  // the cursor has just moved onto a button (for the sound)
inline bool g_uiAnyHover = false;      // the cursor is over some button (for the hand cursor)
inline int g_sliderDrag = -1;          // which slider is being dragged right now

// Clears the buttons' memory - called when the screen changes so buttons slide in again.
inline void UiResetAnimations() { g_buttonAnims.clear(); }

// Call at the beginning of every frame.
inline void UiBeginFrame() { g_uiAnyHover = false; }

// Returns true once after the cursor moved onto a button.
inline bool UiConsumeHoverStarted() {
    const bool value = g_uiHoverStarted;
    g_uiHoverStarted = false;
    return value;
}

// Picks the button color from the design and the state.
inline Color PickButtonColor(bool neon, ButtonState state, bool lit) {
    if (neon) {
        switch (state) {
            case ButtonState::Correct: return Color{0, 255, 130, 255};
            case ButtonState::Wrong:   return Color{255, 70, 100, 255};
            case ButtonState::Dim:     return Color{90, 95, 130, 255};
            default:                   return lit ? Color{140, 235, 255, 255} : Color{0, 180, 255, 255};
        }
    }
    switch (state) {
        case ButtonState::Correct: return GREEN;
        case ButtonState::Wrong:   return RED;
        case ButtonState::Dim:     return Color{190, 192, 205, 255};
        default:                   return lit ? SKYBLUE : LIGHTGRAY;
    }
}

// A "one call" button: draws itself, plays animations (entrance, hover, press, ring after
// a click) and returns true on the frame in which it was clicked.
inline bool UiButton(const Font& font, int style, Rectangle rect, const std::string& label,
                     const ButtonOpts& o = ButtonOpts{}) {
    const float dt = UiDelta();

    // --- Find (or create) this button's "memory" ---
    const int key = (o.id >= 0) ? o.id
                                : 100000 + static_cast<int>(rect.x) * 7919 + static_cast<int>(rect.y);
    auto found = g_buttonAnims.try_emplace(key);
    ButtonAnim& a = found.first->second;
    if (found.second) {  // the button has just been created
        a.appear = o.entrance ? 0.0f : 1.0f;
        // The lower a button is on the screen, the later it appears - a "cascade".
        a.delay = o.entrance ? (rect.y / static_cast<float>(SCREEN_HEIGHT)) * 0.30f : 0.0f;
    }
    if (a.delay > 0.0f) {
        a.delay -= dt;
    } else {
        a.appear = std::min(1.0f, a.appear + dt * 4.0f);
    }

    const float intro = EaseOutBack(a.appear);
    const float alpha = o.alpha * Clamp01(a.appear * 2.0f);

    // --- Mouse: hover, press, click ---
    const bool active = o.clickable && a.appear >= 0.6f && o.alpha >= 0.6f;
    const Rectangle hitRect{rect.x + o.offsetX, rect.y, rect.width, rect.height};
    const bool hovered = active && CheckCollisionPointRec(GetMousePosition(), hitRect);
    const bool held = hovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
    const bool clicked = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

    if (hovered) {
        g_uiAnyHover = true;
        if (!a.wasHovered) g_uiHoverStarted = true;
    }
    a.wasHovered = hovered;

    // --- Smoothly move values toward their targets (exponential smoothing) ---
    a.hover += ((hovered ? 1.0f : 0.0f) - a.hover) * std::min(1.0f, dt * 16.0f);
    a.press += ((held ? 1.0f : 0.0f) - a.press) * std::min(1.0f, dt * 30.0f);
    if (clicked) a.pulse = 0.0f;
    if (a.pulse >= 0.0f) {
        a.pulse += dt * 2.2f;
        if (a.pulse > 1.0f) a.pulse = -1.0f;
    }

    // --- Geometry: scale (entrance, hover, press) and a slight lift ---
    const float scale = (0.85f + 0.15f * intro) * (1.0f + 0.045f * a.hover - 0.06f * a.press) * o.scale;
    const float centerX = rect.x + rect.width / 2.0f + o.offsetX;
    const float centerY = rect.y + rect.height / 2.0f - 3.0f * a.hover + 2.0f * a.press;
    const Rectangle body{centerX - rect.width * scale / 2.0f, centerY - rect.height * scale / 2.0f,
                         rect.width * scale, rect.height * scale};

    const bool neon = (style == STYLE_NEON);
    const bool lit = a.hover > 0.5f && o.state == ButtonState::Normal;
    const Color color = PickButtonColor(neon, o.state, lit);
    const float wash = 0.12f * a.hover * alpha;  // light "veil" on hover

    switch (style) {
        case STYLE_ROUNDED: {
            // Shadow, dark outline and a rounded fill.
            DrawRectangleRounded(Rectangle{body.x, body.y + 4.0f + 4.0f * a.hover, body.width, body.height},
                                 0.35f, 12, Fade(BLACK, 0.35f * alpha));
            DrawRectangleRounded(body, 0.35f, 12, Fade(DARKGRAY, alpha));
            const Rectangle inner{body.x + 3.0f, body.y + 3.0f, body.width - 6.0f, body.height - 6.0f};
            DrawRectangleRounded(inner, 0.35f, 12, Fade(color, alpha));
            DrawRectangleRounded(inner, 0.35f, 12, Fade(WHITE, wash));
            break;
        }
        case STYLE_NEON: {
            // Dark fill, a glow made of several outlines and a bright border.
            DrawRectangleRec(body, Fade(Color{16, 18, 40, 255}, alpha));
            for (int i = 1; i <= 4; ++i) {
                const float grow = static_cast<float>(i) * 2.0f;
                const Rectangle glow{body.x - grow, body.y - grow, body.width + grow * 2.0f,
                                     body.height + grow * 2.0f};
                DrawRectangleLinesEx(glow, 2.0f,
                                     Fade(color, (0.04f + 0.05f * a.hover) * static_cast<float>(5 - i) * alpha));
            }
            DrawRectangleLinesEx(body, 3.0f, Fade(color, alpha));
            DrawRectangleRec(body, Fade(color, 0.10f * a.hover * alpha));
            break;
        }
        case STYLE_RETRO: {
            // Pixel-style button: hard shadow, light and dark edges.
            DrawRectangleRec(Rectangle{body.x + 4.0f, body.y + 4.0f, body.width, body.height},
                             Fade(BLACK, alpha));
            DrawRectangleRec(body, Fade(color, alpha));
            DrawRectangleRec(Rectangle{body.x, body.y, body.width, 4.0f}, Fade(WHITE, 0.6f * alpha));
            DrawRectangleRec(Rectangle{body.x, body.y, 4.0f, body.height}, Fade(WHITE, 0.6f * alpha));
            DrawRectangleRec(Rectangle{body.x, body.y + body.height - 4.0f, body.width, 4.0f},
                             Fade(BLACK, 0.3f * alpha));
            DrawRectangleRec(Rectangle{body.x + body.width - 4.0f, body.y, 4.0f, body.height},
                             Fade(BLACK, 0.3f * alpha));
            DrawRectangleLinesEx(body, 2.0f, Fade(BLACK, alpha));
            DrawRectangleRec(body, Fade(WHITE, wash));
            break;
        }
        default: {  // STYLE_CLASSIC
            DrawRectangleRec(Rectangle{body.x, body.y + 4.0f + 3.0f * a.hover, body.width, body.height},
                             Fade(BLACK, 0.28f * alpha));
            DrawRectangleRec(body, Fade(color, alpha));
            DrawRectangleRec(body, Fade(WHITE, wash));
            DrawRectangleLinesEx(body, 2.0f, Fade(DARKGRAY, alpha));
            break;
        }
    }

    // --- Ring after a click: expands and fades ---
    if (a.pulse >= 0.0f) {
        const float grow = 6.0f + 44.0f * EaseOutCubic(a.pulse);
        const Rectangle ring{body.x - grow, body.y - grow, body.width + grow * 2.0f,
                             body.height + grow * 2.0f};
        DrawRectangleLinesEx(ring, 3.0f, Fade(neon ? color : WHITE, 0.6f * (1.0f - a.pulse) * alpha));
    }

    // --- Text: wrapped to 2 lines, shrunk when necessary ---
    Color textColor = neon ? WHITE : BLACK;
    if (o.state == ButtonState::Dim) textColor = neon ? Color{170, 170, 195, 255} : DARKGRAY;
    textColor = Fade(textColor, alpha);

    float size = o.fontSize;
    const std::vector<std::string> lines = FitLines(font, label, size, rect.width - 48.0f, 2, 14.0f);
    const float lineHeight = size * 1.2f * scale;
    const float totalHeight = lineHeight * static_cast<float>(lines.size());
    float textY = body.y + (body.height - totalHeight) / 2.0f;
    for (const std::string& line : lines) {
        const Vector2 measured = MeasureTextEx(font, line.c_str(), size * scale, 1.0f);
        const float textX = o.centered ? body.x + (body.width - measured.x) / 2.0f
                                       : body.x + 24.0f * scale;
        DrawTextEx(font, line.c_str(), Vector2{textX, textY}, size * scale, 1.0f, textColor);
        textY += lineHeight;
    }

    return clicked;
}

// Slider controlled with the mouse; `value` changes from 0 to 1.
// Returns true while the player drags it. Dragging also works outside the track.
inline bool UiSlider(Rectangle track, float& value) {
    const int id = static_cast<int>(track.y);
    const Rectangle hitArea{track.x - 14.0f, track.y - 18.0f, track.width + 28.0f, track.height + 36.0f};
    const bool hovered = CheckCollisionPointRec(GetMousePosition(), hitArea);
    if (hovered) g_uiAnyHover = true;

    if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) g_sliderDrag = id;
    if (!IsMouseButtonDown(MOUSE_BUTTON_LEFT) && g_sliderDrag == id) g_sliderDrag = -1;

    const bool dragging = (g_sliderDrag == id);
    if (dragging) value = Clamp01((GetMousePosition().x - track.x) / track.width);

    DrawRectangleRec(track, Color{60, 65, 100, 255});                                       // track
    DrawRectangleRec(Rectangle{track.x, track.y, track.width * value, track.height}, GOLD);  // fill
    const float radius = (dragging ? 18.0f : (hovered ? 16.0f : 14.0f));
    DrawCircleV(Vector2{track.x + track.width * value, track.y + track.height / 2.0f}, radius, WHITE);
    return dragging;
}

// ---------------------------------------------------------------------------
// Particles (confetti, sparks, coins)
// ---------------------------------------------------------------------------

struct Particle {
    Vector2 pos;
    Vector2 vel;     // velocity in pixels per second
    float life;      // seconds left to live
    float maxLife;   // initial lifetime (for smooth fading)
    float size;
    Color color;
    bool round;      // circle or square
};

// Starts a "burst" of particles from the point origin.
// Angles are in radians: 0 - right, -PI/2 - up (the Y axis points down on screen).
inline void SpawnBurst(std::vector<Particle>& particles, Vector2 origin, int count,
                       const std::vector<Color>& palette, float angleMin, float angleMax,
                       float speedMin, float speedMax, bool round) {
    for (int i = 0; i < count; ++i) {
        const float angle = RandomFloat(angleMin, angleMax);
        const float speed = RandomFloat(speedMin, speedMax);
        Particle p;
        p.pos = origin;
        p.vel = Vector2{std::cos(angle) * speed, std::sin(angle) * speed};
        p.maxLife = RandomFloat(0.8f, 1.6f);
        p.life = p.maxLife;
        p.size = RandomFloat(6.0f, 12.0f);
        p.color = palette[static_cast<std::size_t>(GetRandomValue(0, static_cast<int>(palette.size()) - 1))];
        p.round = round;
        particles.push_back(p);
    }
}

// Multicolored confetti going up - for a correct answer.
inline void SpawnConfetti(std::vector<Particle>& particles, Vector2 origin) {
    SpawnBurst(particles, origin, 70, {GOLD, GREEN, SKYBLUE, PINK, ORANGE, VIOLET}, -PI, 0.0f,
               150.0f, 520.0f, false);
}

// Red sparks in all directions - for a wrong answer.
inline void SpawnSparks(std::vector<Particle>& particles, Vector2 origin) {
    SpawnBurst(particles, origin, 45, {RED, MAROON, Color{255, 120, 120, 255}}, -PI, PI, 100.0f,
               360.0f, true);
}

// A golden fountain - for coins and purchases.
inline void SpawnCoinBurst(std::vector<Particle>& particles, Vector2 origin) {
    SpawnBurst(particles, origin, 40, {GOLD, YELLOW, ORANGE}, -PI, 0.0f, 120.0f, 380.0f, true);
}

// Moves particles, applies gravity and removes the "dead" ones.
inline void UpdateParticles(std::vector<Particle>& particles, float dt) {
    for (Particle& p : particles) {
        p.vel.y += 700.0f * dt;  // gravity
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.life -= dt;
    }
    // The "erase-remove" idiom: drop every particle whose life <= 0.
    particles.erase(std::remove_if(particles.begin(), particles.end(),
                                   [](const Particle& p) { return p.life <= 0.0f; }),
                    particles.end());
}

inline void DrawParticles(const std::vector<Particle>& particles) {
    for (const Particle& p : particles) {
        const float alpha = std::clamp(p.life / p.maxLife, 0.0f, 1.0f);  // fade out smoothly
        if (p.round) {
            DrawCircleV(p.pos, p.size * 0.5f, Fade(p.color, alpha));
        } else {
            DrawRectangleV(p.pos, Vector2{p.size, p.size}, Fade(p.color, alpha));
        }
    }
}
