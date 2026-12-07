#pragma once

#include "audio/AnalysisFrame.h"

#include <algorithm>
#include <cmath>

namespace lb
{

// A small, allocation-free voice-led instrument.  It is deliberately separate from the
// sampled band: the singer's current pitch, loudness and spectral brightness are applied
// directly on the audio thread, so the accompaniment cannot sound like an unrelated loop.
class VoiceFollower final
{
public:
    void prepare(double sampleRate) noexcept
    {
        sampleRate_ = std::max(sampleRate, 1.0);
        reset();
    }

    void reset() noexcept
    {
        phase_ = 0.0;
        frequency_ = 0.0f;
        targetFrequency_ = 0.0f;
        gain_ = 0.0f;
        targetGain_ = 0.0f;
        brightness_ = 0.35f;
        targetBrightness_ = brightness_;
    }

    void setAnalysis(const AnalysisFrame& frame) noexcept
    {
        if (frame.isVoiced() && frame.f0Hz >= 60.0f && frame.f0Hz <= 1200.0f && frame.periodicity >= 0.35f)
        {
            targetFrequency_ = frame.f0Hz;
            // Keep the generated layer under the real voice. The limiter is a safety net,
            // not a creative compressor, so the voice layer has its own headroom.
            const float level = std::clamp((frame.rmsDb + 60.0f) / 60.0f, 0.0f, 1.0f);
            targetGain_ = 0.16f * level * std::clamp(frame.periodicity, 0.0f, 1.0f);
            targetBrightness_ = std::clamp(frame.brightness, 0.0f, 1.0f);
        }
        else
        {
            targetGain_ = 0.0f;
        }
    }

    void render(float* left, float* right, int numSamples) noexcept
    {
        if (left == nullptr || numSamples <= 0)
            return;

        const float frequencyCoefficient = static_cast<float>(1.0 - std::exp(-1.0 / (0.025 * sampleRate_)));
        const float gainCoefficient = static_cast<float>(1.0 - std::exp(-1.0 / (0.035 * sampleRate_)));
        const float brightnessCoefficient = static_cast<float>(1.0 - std::exp(-1.0 / (0.050 * sampleRate_)));
        constexpr double twoPi = 6.28318530717958647692;

        for (int i = 0; i < numSamples; ++i)
        {
            frequency_ += (targetFrequency_ - frequency_) * frequencyCoefficient;
            gain_ += (targetGain_ - gain_) * gainCoefficient;
            brightness_ += (targetBrightness_ - brightness_) * brightnessCoefficient;

            if (frequency_ > 1.0f)
            {
                phase_ += twoPi * static_cast<double>(frequency_) / sampleRate_;
                phase_ -= twoPi * std::floor(phase_ / twoPi);
            }

            const float fundamental = static_cast<float>(std::sin(phase_));
            const float second = static_cast<float>(std::sin(phase_ * 2.0));
            const float third = static_cast<float>(std::sin(phase_ * 3.0));
            const float tone = fundamental * (0.80f - 0.25f * brightness_) + second * (0.16f + 0.18f * brightness_)
                               + third * (0.04f + 0.12f * brightness_);
            const float sample = tone * gain_;
            left[i] += sample;
            if (right != nullptr)
                right[i] += sample;
        }
    }

private:
    double sampleRate_ = 48000.0;
    double phase_ = 0.0;
    float frequency_ = 0.0f;
    float targetFrequency_ = 0.0f;
    float gain_ = 0.0f;
    float targetGain_ = 0.0f;
    float brightness_ = 0.35f;
    float targetBrightness_ = 0.35f;
};

} // namespace lb
