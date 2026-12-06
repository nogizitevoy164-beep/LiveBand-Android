#include "music/ChordEngine.h"

#include <algorithm>
#include <cmath>

namespace lb
{
namespace
{
constexpr int majorScale[7] = { 0, 2, 4, 5, 7, 9, 11 };
constexpr int minorScale[7] = { 0, 2, 3, 5, 7, 8, 10 };
}

std::uint16_t Chord::pitchClassMask() const noexcept
{
    if (!isValid())
        return 0;
    const int third = (root + (minor ? 3 : 4)) % 12;
    const int fifth = (root + (diminished ? 6 : 7)) % 12;
    return static_cast<std::uint16_t>((1u << root) | (1u << third) | (1u << fifth));
}

const char* Chord::roman(const Key& key) const noexcept
{
    if (!isValid() || !key.isValid())
        return "-";
    static constexpr const char* majorNames[] = { "I", "ii", "iii", "IV", "V", "vi", "vii(dim)" };
    static constexpr const char* minorNames[] = { "i", "ii(dim)", "III", "iv", "v", "VI", "VII" };
    const int* scale = key.minor ? minorScale : majorScale;
    for (int i = 0; i < 7; ++i)
        if ((key.tonic + scale[i]) % 12 == root)
            return key.minor ? minorNames[i] : majorNames[i];
    return "chromatic";
}

void ChordEngine::reset() noexcept
{
    key_ = {};
    pitchClasses_.fill(0.0f);
    current_ = {};
}

void ChordEngine::setKey(const Key& key) noexcept
{
    if (key != key_)
    {
        key_ = key;
        // Pitch classes are absolute, not relative to the key.  Do not throw away the
        // current bar just because the key estimator moved from its provisional guess to
        // a better one while the singer is still holding a phrase.
        current_ = {};
    }
}

void ChordEngine::addPitch(double midi, float weight) noexcept
{
    if (midi <= 0.0 || !std::isfinite(midi))
        return;
    const int pc = (static_cast<int>(std::lround(midi)) % 12 + 12) % 12;
    pitchClasses_[static_cast<std::size_t>(pc)] += std::max(0.0f, weight);
}

Chord ChordEngine::endBar() noexcept
{
    current_ = choose(key_, pitchClasses_, current_, settings_);
    pitchClasses_.fill(0.0f);
    return current_;
}

Chord ChordEngine::choose(const Key& key, const std::array<float, 12>& pitchClasses, const Chord& previous,
                          const Settings& settings) noexcept
{
    if (!key.isValid())
        return {};
    const int* scale = key.minor ? minorScale : majorScale;
    Chord best;
    float bestScore = -1.0e9f;
    float second = -1.0e9f;
    for (int degree = 0; degree < 7; ++degree)
    {
        const int root = (key.tonic + scale[degree]) % 12;
        const bool minor = key.minor ? (degree == 0 || degree == 3 || degree == 4) : (degree == 1 || degree == 2 || degree == 5);
        const bool diminished = key.minor ? degree == 1 : degree == 6;
        Chord chord { root, minor, diminished, 0.0f };
        const auto mask = chord.pitchClassMask();
        float score = 0.0f;
        float total = 0.0f;
        for (int pc = 0; pc < 12; ++pc)
        {
            const float energy = pitchClasses[static_cast<std::size_t>(pc)];
            total += energy;
            if ((mask & (1u << pc)) != 0)
                score += energy * (pc == root ? settings.rootWeight : 1.0f);
            else
                score -= 0.15f * energy;
        }
        if (previous.isValid())
        {
            const int distance = std::min((root - previous.root + 12) % 12, (previous.root - root + 12) % 12);
            score -= settings.transitionPenalty * static_cast<float>(distance);
            if (root == previous.root && minor == previous.minor)
                score += settings.inertia * std::max(total, 1.0f);
        }
        if (score > bestScore)
        {
            second = bestScore;
            bestScore = score;
            best = chord;
        }
        else
        {
            second = std::max(second, score);
        }
    }
    best.confidence = std::clamp((bestScore - second) / std::max(std::abs(bestScore), 1.0f), 0.0f, 1.0f);
    return best;
}

} // namespace lb
