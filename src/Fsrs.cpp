#include "Fsrs.h"

#include <algorithm>
#include <cmath>

namespace word {
namespace {
constexpr double w[] = {
    0.212, 1.2931, 2.3065, 8.2956, 6.4133, 0.8334, 3.0194,
    0.001, 1.8722, 0.1666, 0.796, 1.4835, 0.0614, 0.2629,
    1.6483, 0.6014, 1.8729, 0.5425, 0.0912, 0.0658, 0.1542
};
constexpr double minStability = 0.001;
constexpr int maxInterval = 36500;

double factor() { return std::pow(0.9, -1.0 / w[20]) - 1.0; }
double initialDifficultyUnclamped(int grade) {
    return w[4] - std::exp(w[5] * (grade - 1)) + 1.0;
}
}

Fsrs::Fsrs(double retention)
    : m_retention(std::isfinite(retention) ? std::clamp(retention, 0.7, 0.99) : 0.9) {}

double Fsrs::initialDifficulty(MemoryRating rating) {
    return std::clamp(initialDifficultyUnclamped(static_cast<int>(rating)), 1.0, 10.0);
}

double Fsrs::retrievability(double stability, double elapsedDays) const {
    if (!std::isfinite(stability) || stability <= 0.0) return 0.0;
    if (!std::isfinite(elapsedDays)) return 0.0;
    return std::pow(1.0 + factor() * std::max(0.0, elapsedDays) / stability, -w[20]);
}

int Fsrs::intervalDays(double stability) const {
    if (!std::isfinite(stability) || stability <= 0.0) return 1;
    const double days = stability / factor() * (std::pow(m_retention, -1.0 / w[20]) - 1.0);
    // Match Python's round-to-even for half-day ties in the reference scheduler.
    const double lower = std::floor(days);
    const double fraction = days - lower;
    const double rounded = fraction == 0.5
        ? lower + (std::fmod(lower, 2.0) == 0.0 ? 0.0 : 1.0)
        : std::floor(days + 0.5);
    return static_cast<int>(std::clamp(rounded, 1.0, static_cast<double>(maxInterval)));
}

MemoryState Fsrs::review(MemoryState state, MemoryRating rating, int elapsedDays) const {
    const int grade = std::clamp(static_cast<int>(rating), 1, 4);
    if (!std::isfinite(state.stability) || !std::isfinite(state.difficulty) ||
        state.stability <= 0.0 || state.difficulty < 1.0 || state.difficulty > 10.0) {
        return {w[grade - 1], std::clamp(initialDifficultyUnclamped(grade), 1.0, 10.0)};
    }

    const double s = std::max(minStability, state.stability);
    const double d = state.difficulty;
    double nextStability;
    if (elapsedDays <= 0) {
        double increase = std::exp(w[17] * (grade - 3 + w[18])) * std::pow(s, -w[19]);
        if (grade >= 2) increase = std::max(1.0, increase);
        nextStability = s * increase;
    } else {
        const double r = retrievability(s, elapsedDays);
        if (grade == 1) {
            const double longTerm = w[11] * std::pow(d, -w[12]) *
                (std::pow(s + 1.0, w[13]) - 1.0) * std::exp(w[14] * (1.0 - r));
            const double shortTerm = s / std::exp(w[17] * w[18]);
            nextStability = std::min(longTerm, shortTerm);
        } else {
            const double hard = grade == 2 ? w[15] : 1.0;
            const double easy = grade == 4 ? w[16] : 1.0;
            nextStability = s * (1.0 + std::exp(w[8]) * (11.0 - d) *
                std::pow(s, -w[9]) * (std::exp(w[10] * (1.0 - r)) - 1.0) * hard * easy);
        }
    }

    const double damped = d - w[6] * (grade - 3) * (10.0 - d) / 9.0;
    const double nextDifficulty = w[7] * initialDifficultyUnclamped(4) + (1.0 - w[7]) * damped;
    return {std::max(minStability, nextStability), std::clamp(nextDifficulty, 1.0, 10.0)};
}

} // namespace word
