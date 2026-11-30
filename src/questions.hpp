// questions.hpp - the question database: parsing the built-in packs and choosing questions.
//
// The questions themselves live in questions_ru.hpp, questions_uk.hpp and questions_en.hpp
// as plain text (one question per line, see those files for the format). This header turns
// that text into Question objects and decides which question comes next.
//
// A .hpp file is a "header": code that other files include with #include "questions.hpp".

#pragma once  // protection: the file is never included twice

#include <algorithm>  // std::shuffle
#include <array>      // std::array - a fixed-size array
#include <cstddef>    // std::size_t
#include <random>     // random number generator
#include <string>     // std::string
#include <vector>     // std::vector - a dynamic array

#include "questions_en.hpp"
#include "questions_ru.hpp"
#include "questions_uk.hpp"
#include "strings.hpp"

constexpr int DIFFICULTY_COUNT = 3;  // 1 = easy, 2 = medium, 3 = hard

// One question: text, four answers, the index of the correct answer (0..3) and difficulty.
struct Question {
    std::string text;
    std::array<std::string, 4> answers;
    int correct = 0;
    int difficulty = 1;  // 1..3
};

// Splits `line` at every '|' character.
inline std::vector<std::string> SplitFields(const std::string& line) {
    std::vector<std::string> fields;
    std::string current;
    for (char c : line) {
        if (c == '|') {
            fields.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    fields.push_back(current);
    return fields;
}

// Removes spaces, tabs and '\r' from both ends of a string.
inline std::string Trim(const std::string& s) {
    const char* blanks = " \t\r\n";
    const std::size_t begin = s.find_first_not_of(blanks);
    if (begin == std::string::npos) return "";
    const std::size_t end = s.find_last_not_of(blanks);
    return s.substr(begin, end - begin + 1);
}

// Parses a question pack: one question per line,
//   difficulty|question|correct answer|wrong 1|wrong 2|wrong 3
// Broken lines (wrong field count, empty text, difficulty outside 1..3) are skipped.
// In the returned questions the correct answer is at index 0 (shuffled later).
inline std::vector<Question> ParsePack(const std::string& pack) {
    std::vector<Question> questions;
    std::size_t start = 0;
    while (start <= pack.size()) {
        std::size_t end = pack.find('\n', start);
        if (end == std::string::npos) end = pack.size();
        const std::string line = Trim(pack.substr(start, end - start));
        start = end + 1;
        if (line.empty()) continue;

        const std::vector<std::string> f = SplitFields(line);
        if (f.size() != 6) continue;
        const std::string difficultyText = Trim(f[0]);
        if (difficultyText.size() != 1 || difficultyText[0] < '1' || difficultyText[0] > '3') continue;

        Question q;
        q.difficulty = difficultyText[0] - '0';
        q.text = Trim(f[1]);
        for (std::size_t i = 0; i < 4; ++i) q.answers[i] = Trim(f[2 + i]);
        q.correct = 0;
        const bool complete = !q.text.empty() &&
                              std::all_of(q.answers.begin(), q.answers.end(),
                                          [](const std::string& a) { return !a.empty(); });
        if (complete) questions.push_back(q);
    }
    return questions;
}

// Returns the built-in question pack for a language.
inline std::vector<Question> LoadQuestionBank(Lang lang) {
    switch (lang) {
        case Lang::Uk: return ParsePack(QUESTIONS_UK);
        case Lang::En: return ParsePack(QUESTIONS_EN);
        default:       return ParsePack(QUESTIONS_RU);
    }
}

// Shuffles the answers of a question and recomputes the index of the correct one.
// Question& is a "reference": the function changes the question itself, not a copy.
inline void ShuffleAnswers(Question& q, std::mt19937& rng) {
    std::array<int, 4> order = {0, 1, 2, 3};
    std::shuffle(order.begin(), order.end(), rng);

    std::array<std::string, 4> shuffled;
    int newCorrect = 0;
    for (int i = 0; i < 4; ++i) {
        shuffled[static_cast<std::size_t>(i)] = q.answers[static_cast<std::size_t>(order[static_cast<std::size_t>(i)])];
        if (order[static_cast<std::size_t>(i)] == q.correct) {
            newCorrect = i;  // the correct answer moved to position i
        }
    }
    q.answers = shuffled;
    q.correct = newCorrect;
}

// A deck of questions for one game. Every question is used at most once per game; the
// deck keeps one shuffled pile per difficulty.
struct Deck {
    std::array<std::vector<Question>, DIFFICULTY_COUNT> piles;
};

// Builds a fresh, shuffled deck from a question bank.
inline Deck MakeDeck(const std::vector<Question>& bank, std::mt19937& rng) {
    Deck deck;
    for (const Question& q : bank) {
        deck.piles[static_cast<std::size_t>(q.difficulty - 1)].push_back(q);
    }
    for (std::vector<Question>& pile : deck.piles) {
        std::shuffle(pile.begin(), pile.end(), rng);
    }
    return deck;
}

// The difficulty (0..2) that suits a player with the given streak of correct answers:
// the longer the streak, the harder the questions.
inline std::size_t WantedPile(int streak) {
    if (streak < 8) return 0;
    if (streak < 20) return 1;
    return 2;
}

// Takes the next question for the given streak out of the deck and shuffles its answers.
// If the wanted difficulty is used up, it falls back to harder piles first, then easier
// ones. Returns false when the deck is empty (the player has seen every question).
inline bool DrawFromDeck(Deck& deck, int streak, std::mt19937& rng, Question& out) {
    const std::size_t wanted = WantedPile(streak);
    // Search order: wanted, harder ones, then easier ones.
    std::array<std::size_t, DIFFICULTY_COUNT> order{};
    std::size_t n = 0;
    for (std::size_t i = wanted; i < DIFFICULTY_COUNT; ++i) order[n++] = i;
    for (std::size_t i = wanted; i > 0; --i) order[n++] = i - 1;

    for (std::size_t pileIndex : order) {
        std::vector<Question>& pile = deck.piles[pileIndex];
        if (pile.empty()) continue;
        out = pile.back();
        pile.pop_back();
        ShuffleAnswers(out, rng);
        return true;
    }
    return false;
}
