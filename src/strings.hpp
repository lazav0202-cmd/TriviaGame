// strings.hpp - all user-visible texts of the game in three languages.
//
// To add a new text, add ONE line to STRING_LIST below: a key plus the Russian, Ukrainian
// and English versions (in this order). The enum Str and the lookup table are both
// generated from that single list, so a key can never get out of sync with its texts.
// Texts containing %d / %s are printf-style formats used with TextFormat() in main.cpp.

#pragma once

#include <array>
#include <cstddef>

// Supported interface / question languages. The order matches the columns of STRING_LIST.
enum class Lang { Ru = 0, Uk = 1, En = 2 };
constexpr int LANG_COUNT = 3;

// Two-letter ISO code of a language (used in the save file and for text-to-speech).
constexpr const char* LangCode(Lang lang) {
    switch (lang) {
        case Lang::Uk: return "uk";
        case Lang::En: return "en";
        default:       return "ru";
    }
}

// Name of a language written in that language itself.
constexpr const char* LangNativeName(Lang lang) {
    switch (lang) {
        case Lang::Uk: return "Українська";
        case Lang::En: return "English";
        default:       return "Русский";
    }
}

// Converts a code from the save file back to a language (Russian if unknown).
constexpr Lang LangFromCode(const char* a, const char* b) {
    // Compares the two characters a, b with the known codes without <cstring>.
    if (a[0] == 'u' && b[0] == 'k') return Lang::Uk;
    if (a[0] == 'e' && b[0] == 'n') return Lang::En;
    return Lang::Ru;
}

// clang-format off
#define STRING_LIST(X) \
    /* ---- main menu ---- */ \
    X(MENU_SUBTITLE_FMT, "Викторина по программированию — вопросов: %d", "Вікторина з програмування — запитань: %d", "A programming quiz — %d questions") \
    X(MENU_BEST_FMT, "Рекорд серии: %d", "Рекорд серії: %d", "Best streak: %d") \
    X(MENU_PLAY, "Играть", "Грати", "Play") \
    X(MENU_SHOP, "Магазин", "Крамниця", "Shop") \
    X(MENU_SETTINGS, "Настройки", "Налаштування", "Settings") \
    X(MENU_ABOUT, "Об авторе", "Про автора", "About") \
    X(MENU_QUIT, "Выйти", "Вийти", "Quit") \
    X(BACK, "Назад", "Назад", "Back") \
    /* ---- HUD ---- */ \
    X(COINS_FMT, "Монеты: %d", "Монети: %d", "Coins: %d") \
    X(UNTIL_REWARD, "до награды", "до нагороди", "to reward") \
    X(STREAK_FMT, "Серия: %d", "Серія: %d", "Streak: %d") \
    X(RECORD_FMT, "Рекорд: %d", "Рекорд: %d", "Best: %d") \
    X(QUESTION_FMT, "Вопрос %d", "Запитання %d", "Question %d") \
    X(REWARD_FMT, "+%d монет!", "+%d монет!", "+%d coins!") \
    /* ---- settings ---- */ \
    X(SETTINGS_TITLE, "Настройки", "Налаштування", "Settings") \
    X(MUSIC_VOLUME_FMT, "Громкость музыки: %d%%", "Гучність музики: %d%%", "Music volume: %d%%") \
    X(SFX_VOLUME_FMT, "Громкость звуков: %d%%", "Гучність звуків: %d%%", "Sound volume: %d%%") \
    X(EFFECTS_LABEL, "Эффекты (частицы, тряска): ", "Ефекти (частинки, тряска): ", "Effects (particles, shake): ") \
    X(DISPLAY_LABEL, "Режим экрана: ", "Режим екрана: ", "Screen mode: ") \
    X(LANGUAGE_LABEL, "Язык: ", "Мова: ", "Language: ") \
    X(VOICE_LABEL, "Озвучка вопросов: ", "Озвучення запитань: ", "Read questions aloud: ") \
    X(ON, "вкл", "увімк.", "on") \
    X(OFF, "выкл", "вимк.", "off") \
    X(FULLSCREEN, "полный экран", "повний екран", "fullscreen") \
    X(WINDOWED, "в окне", "у вікні", "windowed") \
    /* ---- shop ---- */ \
    X(SHOP_TITLE, "Магазин", "Крамниця", "Shop") \
    X(SHOP_BUTTONS, "Дизайн кнопок", "Дизайн кнопок", "Button design") \
    X(SHOP_MUSIC, "Музыка", "Музика", "Music") \
    X(ITEM_SELECTED, "(выбрано)", "(обрано)", "(selected)") \
    X(ITEM_SELECT, "(выбрать)", "(обрати)", "(select)") \
    X(COINS_WORD, "монет", "монет", "coins") \
    X(NOT_ENOUGH, "Не хватает монет!", "Не вистачає монет!", "Not enough coins!") \
    X(BOUGHT_FMT, "Куплено: %s", "Придбано: %s", "Purchased: %s") \
    X(SHOP_INFO_FMT, "Каждые %d верных ответов дают +%d монет", "Кожні %d правильних відповідей дають +%d монет", "Every %d correct answers give +%d coins") \
    X(STYLE_NAME_0, "Классика", "Класика", "Classic") \
    X(STYLE_NAME_1, "Закруглённые", "Заокруглені", "Rounded") \
    X(STYLE_NAME_2, "Неон", "Неон", "Neon") \
    X(STYLE_NAME_3, "Ретро", "Ретро", "Retro") \
    X(MUSIC_NAME_0, "Спокойная", "Спокійна", "Calm") \
    X(MUSIC_NAME_1, "Аркада", "Аркада", "Arcade") \
    X(MUSIC_NAME_2, "Мечта", "Мрія", "Dream") \
    /* ---- about ---- */ \
    X(ABOUT_TITLE, "Об авторе", "Про автора", "About") \
    X(AUTHOR_FMT, "Автор: %s", "Автор: %s", "Author: %s") \
    X(ABOUT_TEXT_1, "Programming Trivia — викторина по программированию. Это моя первая игра на C++.", "Programming Trivia — вікторина з програмування. Це моя перша гра на C++.", "Programming Trivia is a programming quiz. It is my first game in C++.") \
    X(ABOUT_TEXT_2, "Написана на C++20 с библиотекой raylib. Вопросы есть на русском, украинском и английском, а вся музыка и звуки создаются в коде, без аудиофайлов.", "Написана на C++20 з бібліотекою raylib. Запитання є російською, українською та англійською, а вся музика і звуки створюються в коді, без аудіофайлів.", "Written in C++20 with the raylib library. Questions are available in Russian, Ukrainian and English, and all music and sounds are generated in code, without audio files.") \
    X(ABOUT_CREDITS, "Шрифт: Inter (SIL Open Font License)", "Шрифт: Inter (SIL Open Font License)", "Font: Inter (SIL Open Font License)") \
    X(VERSION_FMT, "Версия %s", "Версія %s", "Version %s") \
    /* ---- game ---- */ \
    X(GAME_OVER, "Игра окончена!", "Гру закінчено!", "Game over!") \
    X(ALL_DONE, "Ты ответил на все вопросы!", "Ти відповів на всі запитання!", "You answered every question!") \
    X(MISTAKE_IN, "Ты ошибся в вопросе:", "Ти помилився в запитанні:", "You got this one wrong:") \
    X(CORRECT_ANSWER_FMT, "Правильный ответ: %s", "Правильна відповідь: %s", "Correct answer: %s") \
    X(NEW_RECORD, "Новый рекорд!", "Новий рекорд!", "New record!") \
    X(PLAY_AGAIN, "Играть снова", "Грати знову", "Play again") \
    X(TO_MENU, "В меню", "До меню", "Main menu") \
    X(RIGHT, "Верно!", "Правильно!", "Correct!") \
    X(WRONG_END, "Неправильно! Игра окончена", "Неправильно! Гру закінчено", "Wrong! Game over") \
    X(HINT_ASK, "Кликни по ответу или нажми 1-4. R — озвучить. Esc — меню", "Клацни відповідь або натисни 1-4. R — озвучити. Esc — меню", "Click an answer or press 1-4. R: read aloud. Esc: menu") \
    X(HINT_REVEAL, "Пробел или Enter — пропустить паузу", "Пробіл або Enter — пропустити паузу", "Space or Enter: skip the pause") \
    /* ---- text-to-speech messages ---- */ \
    X(SPEECH_NO_VOICE, "Для этого языка не найден голос озвучки", "Для цієї мови не знайдено голос озвучення", "No text-to-speech voice found for this language") \
    X(SPEECH_FAILED, "Озвучка недоступна в этой системе", "Озвучення недоступне в цій системі", "Text-to-speech is not available on this system")
// clang-format on

// The enum of all keys: Str::MENU_PLAY, Str::BACK, ...
enum class Str : int {
#define X(key, ru, uk, en) key,
    STRING_LIST(X)
#undef X
        COUNT
};

struct Text {
    const char* ru;
    const char* uk;
    const char* en;
};

// The table of texts, in the same order as the enum.
inline constexpr std::array<Text, static_cast<std::size_t>(Str::COUNT)> TEXTS = {{
#define X(key, ru, uk, en) {ru, uk, en},
    STRING_LIST(X)
#undef X
}};

// Returns the text `key` in the language `lang`.
inline const char* Tr(Lang lang, Str key) {
    const Text& t = TEXTS[static_cast<std::size_t>(key)];
    switch (lang) {
        case Lang::Uk: return t.uk;
        case Lang::En: return t.en;
        default:       return t.ru;
    }
}
