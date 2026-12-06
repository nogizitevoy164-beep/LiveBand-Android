#include "music/TempoEstimator.h"

#include <algorithm>
#include <cmath>

namespace lb
{

void TempoEstimator::reset() noexcept
{
    onsetCount_ = 0;
    onsetWrite_ = 0;
    firstOnset_ = -1.0;
    lastUpdate_ = -1.0;
    candidateSince_ = -1.0;
    candidateBpm_ = settings_.defaultBpm;
    bpm_ = settings_.defaultBpm;
    locked_ = false;
    result_ = {};
    result_.bpm = bpm_;
    result_.candidateBpm = candidateBpm_;
}

void TempoEstimator::addOnset(double seconds, float strength) noexcept
{
    if (firstOnset_ < 0.0)
        firstOnset_ = seconds;

    onsetTimes_[static_cast<std::size_t>(onsetWrite_)] = seconds;
    onsetStrengths_[static_cast<std::size_t>(onsetWrite_)] = std::max(strength, 0.01f);
    onsetWrite_ = (onsetWrite_ + 1) % maxOnsets;
    onsetCount_ = std::min(onsetCount_ + 1, maxOnsets);

    // Discard the oldest portion by marking it as outside the rolling window.  Keeping the
    // circular storage bounded is more important than compacting it on every frame.
    for (int i = 0; i < onsetCount_; ++i)
    {
        const int index = (onsetWrite_ - onsetCount_ + i + maxOnsets) % maxOnsets;
        if (seconds - onsetTimes_[static_cast<std::size_t>(index)] > settings_.windowSeconds)
            onsetTimes_[static_cast<std::size_t>(index)] = seconds - settings_.windowSeconds - 1.0;
    }
}

void TempoEstimator::calculate(double seconds) noexcept
{
    if (onsetCount_ < 2)
        return;

    const double minPeriod = 60.0 / std::max(settings_.maxBpm, settings_.minBpm + 1.0);
    const double maxPeriod = 60.0 / std::max(settings_.minBpm, 1.0);
    const double gridBpm = std::max(settings_.gridBpm, 0.1);
    const int gridCount = std::min(maxGrid, std::max(2, static_cast<int>(std::floor((settings_.maxBpm - settings_.minBpm) / gridBpm)) + 1));
    double bestScore = -1.0;
    double secondScore = -1.0;
    double bestBpm = bpm_;
    double totalWeight = 0.0;

    for (int gi = 0; gi < gridCount; ++gi)
    {
        const double bpm = settings_.minBpm + gi * gridBpm;
        if (bpm > settings_.maxBpm + 1.0e-9)
            break;
        const double period = 60.0 / bpm;
        double score = 0.0;
        double weight = 0.0;

        for (int ai = 0; ai < onsetCount_; ++ai)
        {
            const int a = (onsetWrite_ - onsetCount_ + ai + maxOnsets) % maxOnsets;
            const double ta = onsetTimes_[static_cast<std::size_t>(a)];
            if (seconds - ta > settings_.windowSeconds || ta < firstOnset_ - 1.0)
                continue;
            for (int bi = ai + 1; bi < onsetCount_; ++bi)
            {
                const int b = (onsetWrite_ - onsetCount_ + bi + maxOnsets) % maxOnsets;
                const double interval = onsetTimes_[static_cast<std::size_t>(b)] - ta;
                if (interval < minPeriod || interval > maxPeriod * 4.0)
                    continue;
                const int beats = std::clamp(static_cast<int>(std::lround(interval / period)), 1, 8);
                const double error = std::abs(interval - beats * period) / period;
                const double pairWeight = static_cast<double>(onsetStrengths_[static_cast<std::size_t>(a)]
                                                              * onsetStrengths_[static_cast<std::size_t>(b)])
                                          / static_cast<double>(beats);
                score += pairWeight * std::exp(-10.0 * error * error);
                weight += pairWeight;
            }
        }

        if (weight > 0.0)
            score /= weight;
        totalWeight = std::max(totalWeight, weight);
        if (score > bestScore)
        {
            secondScore = bestScore;
            bestScore = score;
            bestBpm = bpm;
        }
        else if (score > secondScore)
        {
            secondScore = score;
        }
    }

    if (bestScore < 0.0)
        return;

    // A very small margin is intentionally treated as uncertain: octave and half-time
    // aliases are common in a singer's onset stream.
    const double margin = std::max(0.0, bestScore - std::max(0.0, secondScore));
    const double confidence = std::clamp(0.65 * bestScore + 0.75 * margin, 0.0, 1.0);
    if (std::abs(bestBpm - candidateBpm_) > 1.5)
    {
        candidateBpm_ = bestBpm;
        candidateSince_ = seconds;
    }
    else if (candidateSince_ < 0.0)
    {
        candidateSince_ = seconds;
    }

    const bool candidateStable = candidateSince_ >= 0.0 && seconds - candidateSince_ >= settings_.lockSeconds;
    if (confidence >= settings_.lockConfidence && onsetCount_ >= settings_.minOnsetsToLock && candidateStable)
        locked_ = true;

    const double maxStep = std::max(0.0, settings_.maxTempoStepPerSecond)
                           * std::max(0.0, seconds - std::max(lastUpdate_, seconds - 0.1));
    const double target = locked_ ? candidateBpm_ : bestBpm;
    if (maxStep > 0.0)
        bpm_ += std::clamp(target - bpm_, -maxStep * settings_.defaultBpm, maxStep * settings_.defaultBpm);
    else
        bpm_ = target;

    result_.bpm = bpm_;
    result_.candidateBpm = candidateBpm_;
    result_.confidence = confidence;
    result_.onsets = onsetCount_;
    result_.secondsSinceFirstOnset = firstOnset_ >= 0.0 ? seconds - firstOnset_ : 0.0;
    result_.locked = locked_;
    (void) totalWeight;
}

TempoEstimator::Result TempoEstimator::process(double seconds, float onsetStrength, bool voiced, float rmsDb) noexcept
{
    if (lastUpdate_ < 0.0)
        lastUpdate_ = seconds;

    // OnsetDetector and pitch onset already combine spectral and melodic evidence.  Requiring
    // either voiced energy or a clearly strong onset rejects keyboard/room noise in file mode.
    if (onsetStrength > 0.0f && (voiced || (rmsDb > -30.0f && onsetStrength > 0.25f)))
        addOnset(seconds, onsetStrength);

    if (onsetStrength > 0.0f || lastUpdate_ < 0.0 || seconds - lastUpdate_ > 0.25)
        calculate(seconds);
    lastUpdate_ = seconds;
    return result_;
}

} // namespace lb
