#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace lb
{

// Estimates a quarter-note tempo from vocal onsets.  The estimator deliberately keeps a
// bounded onset history and does all work in fixed-size arrays so it can also be used from a
// realtime-adjacent analysis worker without allocating.
class TempoEstimator
{
public:
    struct Settings
    {
        double defaultBpm = 100.0;
        double minBpm = 55.0;
        double maxBpm = 180.0;
        double gridBpm = 0.5;
        double windowSeconds = 8.0;
        double lockConfidence = 0.58;
        double lockSeconds = 1.0;
        int minOnsetsToLock = 5;
        double maxTempoStepPerSecond = 0.06; // six percent per second
    };

    struct Result
    {
        double bpm = 100.0;
        double confidence = 0.0;
        double candidateBpm = 100.0;
        int onsets = 0;
        double secondsSinceFirstOnset = 0.0;
        bool locked = false;
    };

    void setSettings(const Settings& settings) noexcept { settings_ = settings; reset(); }
    const Settings& settings() const noexcept { return settings_; }
    void reset() noexcept;

    // Call once per analysis frame. onsets are vocal note/spectral onsets; the frame's
    // voicing and level are used only to reject isolated non-vocal transients.
    Result process(double seconds, float onsetStrength, bool voiced, float rmsDb) noexcept;
    Result estimate() const noexcept { return result_; }

private:
    static constexpr int maxOnsets = 96;
    static constexpr int maxGrid = 260;

    void addOnset(double seconds, float strength) noexcept;
    void calculate(double seconds) noexcept;

    Settings settings_;
    std::array<double, maxOnsets> onsetTimes_ {};
    std::array<float, maxOnsets> onsetStrengths_ {};
    int onsetCount_ = 0;
    int onsetWrite_ = 0;
    double firstOnset_ = -1.0;
    double lastUpdate_ = -1.0;
    double candidateSince_ = -1.0;
    double candidateBpm_ = 100.0;
    double bpm_ = 100.0;
    bool locked_ = false;
    Result result_;
};

} // namespace lb
