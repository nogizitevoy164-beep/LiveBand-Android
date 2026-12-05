#pragma once

#include <cstdint>

namespace lb
{

enum class StyleKind : std::uint8_t
{
    ballad,
    pop,
    rock
};

// Selects an accompaniment family from the already-estimated tempo and vocal energy.  The
// hold time prevents a single loud syllable or an octave tempo alias from changing grooves.
class StyleSelector
{
public:
    struct Settings
    {
        double balladMaxBpm = 84.0;
        double rockMinBpm = 126.0;
        float rockEnergyDb = -18.0f;
        double holdSeconds = 2.0;
    };

    void setSettings(const Settings& settings) noexcept { settings_ = settings; reset(); }
    void reset() noexcept;
    StyleKind process(double seconds, double bpm, float rmsDb, bool active) noexcept;
    StyleKind current() const noexcept { return current_; }
    static const char* name(StyleKind kind) noexcept;

private:
    Settings settings_;
    StyleKind current_ = StyleKind::pop;
    StyleKind candidate_ = StyleKind::pop;
    double candidateSince_ = -1.0;
};

} // namespace lb
