#include "music/StyleSelector.h"

namespace lb
{

void StyleSelector::reset() noexcept
{
    current_ = StyleKind::pop;
    candidate_ = current_;
    candidateSince_ = -1.0;
}

StyleKind StyleSelector::process(double seconds, double bpm, float rmsDb, bool active) noexcept
{
    if (!active)
        return current_;

    const StyleKind next = bpm <= settings_.balladMaxBpm
                               ? StyleKind::ballad
                               : (bpm >= settings_.rockMinBpm || rmsDb >= settings_.rockEnergyDb ? StyleKind::rock : StyleKind::pop);
    if (next != candidate_)
    {
        candidate_ = next;
        candidateSince_ = seconds;
    }
    else if (candidateSince_ < 0.0)
    {
        candidateSince_ = seconds;
    }
    if (candidate_ != current_ && candidateSince_ >= 0.0 && seconds - candidateSince_ >= settings_.holdSeconds)
        current_ = candidate_;
    return current_;
}

const char* StyleSelector::name(StyleKind kind) noexcept
{
    switch (kind)
    {
        case StyleKind::ballad: return "Ballad";
        case StyleKind::rock:   return "Rock";
        case StyleKind::pop:    break;
    }
    return "Pop";
}

} // namespace lb
