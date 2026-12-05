#pragma once

#include <algorithm>

namespace lb
{

// A small adaptive gate used by the automatic arranger.  It learns the room/headset floor
// before opening, then uses attack/release hysteresis so consonants do not restart the band
// and short gaps do not stop it.
class VoiceActivityDetector
{
public:
    struct Settings
    {
        double calibrationSeconds = 1.5;
        double thresholdDb = 8.0;
        double absoluteGateDb = -48.0;
        double attackSeconds = 0.08;
        double releaseSeconds = 3.5;
        float targetPeak = 0.75f;
    };

    struct Result
    {
        bool active = false;
        bool started = false;
        bool stopped = false;
        bool calibrated = false;
        float noiseFloorDb = -60.0f;
        float gateDb = -48.0f;
        float inputGain = 1.0f;
        double silenceSeconds = 0.0;
    };

    void setSettings(const Settings& settings) noexcept { settings_ = settings; reset(); }
    void reset() noexcept;
    Result process(double seconds, float rmsDb, bool pitched, float periodicity) noexcept;
    Result result() const noexcept { return result_; }

private:
    Settings settings_;
    double startSeconds_ = -1.0;
    double lastSeconds_ = -1.0;
    double voicedSeconds_ = 0.0;
    double silenceSeconds_ = 0.0;
    float noiseFloorDb_ = -60.0f;
    float loudestDb_ = -60.0f;
    bool active_ = false;
    Result result_;
};

} // namespace lb
