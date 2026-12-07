#include "audio/VoiceActivityDetector.h"

#include <cmath>

namespace lb
{

void VoiceActivityDetector::reset() noexcept
{
    startSeconds_ = -1.0;
    lastSeconds_ = -1.0;
    voicedSeconds_ = 0.0;
    silenceSeconds_ = 0.0;
    noiseFloorDb_ = -60.0f;
    loudestDb_ = -60.0f;
    active_ = false;
    result_ = {};
    result_.noiseFloorDb = noiseFloorDb_;
    result_.gateDb = settings_.absoluteGateDb;
}

VoiceActivityDetector::Result VoiceActivityDetector::process(double seconds, float rmsDb, bool pitched, float periodicity) noexcept
{
    result_.started = false;
    result_.stopped = false;
    if (startSeconds_ < 0.0)
        startSeconds_ = seconds;
    const float dt = lastSeconds_ >= 0.0 ? static_cast<float>(std::clamp(seconds - lastSeconds_, 0.0, 0.25)) : 0.0f;
    lastSeconds_ = seconds;

    const bool calibration = seconds - startSeconds_ < settings_.calibrationSeconds;
    if (calibration || (!active_ && !pitched))
    {
        // A slow minimum/EMA follows air-conditioner and headset noise without following a
        // sung vowel.  The floor is never allowed to make the gate unusably sensitive.
        if (rmsDb < noiseFloorDb_ + 6.0f)
            noiseFloorDb_ = 0.96f * noiseFloorDb_ + 0.04f * rmsDb;
    }
    loudestDb_ = std::max(loudestDb_ * 0.995f, rmsDb);
    const float gate = std::max(static_cast<float>(settings_.absoluteGateDb), noiseFloorDb_ + static_cast<float>(settings_.thresholdDb));
    // Speech contains unvoiced consonants and can briefly defeat a pitch detector.  A
    // clearly energetic syllable is still voice, so it may start the band; the adaptive
    // gate above keeps ordinary room noise from doing the same.
    // A phone microphone can give a stable-looking YIN pitch for fan, handling and
    // speaker leakage. Do not let that start a song by itself: a real voice must be
    // clearly above the learned floor and have coherent periodicity, or be a loud
    // unpitched syllable.
    const bool levelEnough = rmsDb >= std::max(gate, -36.0f);
    const bool pitchedVoice = pitched && periodicity >= 0.50f && rmsDb >= gate + 3.0f;
    const bool energeticSpeech = rmsDb >= std::max(gate + 6.0f, -32.0f);
    const bool candidate = levelEnough && (pitchedVoice || energeticSpeech);

    if (candidate)
    {
        voicedSeconds_ += dt;
        silenceSeconds_ = 0.0;
        if (!active_ && voicedSeconds_ >= settings_.attackSeconds)
        {
            active_ = true;
            result_.started = true;
        }
    }
    else
    {
        voicedSeconds_ = 0.0;
        if (active_)
            silenceSeconds_ += dt;
        if (active_ && silenceSeconds_ >= settings_.releaseSeconds)
        {
            active_ = false;
            result_.stopped = true;
        }
    }

    const float desiredGain = loudestDb_ > -1.0f ? 1.0f : std::pow(10.0f, (static_cast<float>(-3.0) - loudestDb_) / 20.0f);
    result_.active = active_;
    result_.calibrated = seconds - startSeconds_ >= settings_.calibrationSeconds;
    result_.noiseFloorDb = noiseFloorDb_;
    result_.gateDb = gate;
    result_.inputGain = std::clamp(desiredGain, 0.25f, 4.0f);
    result_.silenceSeconds = silenceSeconds_;
    return result_;
}

} // namespace lb
