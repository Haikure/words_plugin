#pragma once

namespace word {

enum class MemoryRating { Again = 1, Hard = 2, Good = 3, Easy = 4 };

struct MemoryState {
    double stability = 0.0; // days at 90% retrievability
    double difficulty = 0.0;
};

// FSRS-6, official default parameters. Scheduling is independent of Qt/SQLite.
// Reference: https://github.com/open-spaced-repetition/py-fsrs
class Fsrs {
public:
    static constexpr int Version = 6;
    explicit Fsrs(double retention = 0.9);

    MemoryState review(MemoryState state, MemoryRating rating, int elapsedDays) const;
    double retrievability(double stability, double elapsedDays) const;
    int intervalDays(double stability) const;
    static double initialDifficulty(MemoryRating rating);

private:
    double m_retention;
};

} // namespace word
