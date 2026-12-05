#pragma once

#include "music/Key.h"

#include <array>
#include <cstdint>

namespace lb
{

struct Chord
{
    int root = -1;
    bool minor = false;
    bool diminished = false;
    float confidence = 0.0f;

    bool isValid() const noexcept { return root >= 0 && root < 12; }
    std::uint16_t pitchClassMask() const noexcept;
    const char* roman(const Key& key) const noexcept;
};

// A bounded diatonic harmonizer.  It scores the notes sung during a bar against the seven
// diatonic triads and applies a small transition cost, so a noisy note does not flip the
// accompaniment every frame.  This is the deterministic baseline for a future HMM/Viterbi
// arranger.
class ChordEngine
{
public:
    struct Settings
    {
        float rootWeight = 1.25f;
        float transitionPenalty = 0.12f;
        float inertia = 0.35f;
    };

    void setSettings(const Settings& settings) noexcept { settings_ = settings; }
    void reset() noexcept;
    void setKey(const Key& key) noexcept;
    void addPitch(double midi, float weight = 1.0f) noexcept;
    Chord endBar() noexcept;
    Chord current() const noexcept { return current_; }
    static Chord choose(const Key& key, const std::array<float, 12>& pitchClasses, const Chord& previous,
                        const Settings& settings) noexcept;
    static Chord choose(const Key& key, const std::array<float, 12>& pitchClasses, const Chord& previous = {}) noexcept
    {
        return choose(key, pitchClasses, previous, Settings {});
    }

private:
    Settings settings_;
    Key key_;
    std::array<float, 12> pitchClasses_ {};
    Chord current_;
};

} // namespace lb
