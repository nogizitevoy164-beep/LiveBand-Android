#include "engine/BandController.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace lb
{
namespace
{
constexpr double startLeadSeconds = 0.1; // time for the command to reach the audio thread
constexpr double tapRunTimeoutSeconds = 2.0;
} // namespace

double BandController::samplesPerBeat(double bpm) const
{
    return 60.0 * engine_.deviceInfo().sampleRate / bpm;
}

void BandController::styleChanged()
{
    if (const auto* style = engine_.style())
        bpm_ = style->defaultBpm;
    taps_.reset();
}

void BandController::setAutomaticMode(bool enabled) noexcept
{
    automaticMode_ = enabled;
    auto settings = keys_.settings();
    settings.autoLock = true;
    settings.allowModulation = enabled;
    settings.minVoiceSeconds = 2.0;
    settings.modulationMargin = 0.18;
    settings.modulationStableSeconds = 1.5;
    settings.modulationMinIntervalSeconds = 6.0;
    keys_.setSettings(settings);
    if (!enabled)
    {
        autoStarted_ = false;
        autoFadingOut_ = false;
        autoFadeGain_ = 1.0f;
        engine_.setBandMasterGain(1.0f);
    }
}

BandController::TapResult BandController::tap(double seconds)
{
    const auto* style = engine_.style();
    if (style == nullptr || engine_.deviceInfo().sampleRate <= 0.0)
        return TapResult::ignored;

    taps_.tap(seconds);
    const auto estimate = taps_.estimate();
    if (estimate.taps < tapsToStart)
        return TapResult::counting;

    const double bpm = style->foldTempo(estimate.bpm());
    const double spb = samplesPerBeat(bpm);
    const auto status = engine_.bandStatus();
    const int latency = engine_.outputLatencySamples();

    if (status.state == BandState::stopped)
    {
        double downbeat = 0.0;
        if (!engine_.sampleAtTime(estimate.timeOfTap(estimate.taps), downbeat))
            return TapResult::ignored;
        bpm_ = bpm;
        engine_.startBand(std::llround(downbeat) - latency, spb, status.section, 0, sentKey_);
        return TapResult::started;
    }
    if (status.state == BandState::playing)
    {
        double anchor = 0.0;
        if (!engine_.sampleAtTime(estimate.timeOfTap(estimate.taps - 1), anchor))
            return TapResult::ignored;
        bpm_ = bpm;
        engine_.steerBand(std::llround(anchor) - latency, spb);
        return TapResult::steered;
    }
    return TapResult::ignored;
}

void BandController::startStop()
{
    const auto status = engine_.bandStatus();
    if (status.state == BandState::playing || status.state == BandState::waiting)
    {
        engine_.stopBand();
        return;
    }
    if (status.state == BandState::ending || engine_.style() == nullptr)
        return;

    double now = 0.0;
    if (!engine_.sampleAtTime(engine_.now(), now))
        return;
    const double spb = samplesPerBeat(bpm_);
    const double rate = engine_.deviceInfo().sampleRate;
    const double downbeat = now + startLeadSeconds * rate + engine_.style()->beatsPerBar * spb;
    taps_.reset();
    engine_.startBand(std::llround(downbeat), spb, status.section, 1, sentKey_);
}

void BandController::stopNow()
{
    taps_.reset();
    engine_.stopBandNow();
}

void BandController::next()
{
    engine_.nextSection();
}

void BandController::fill()
{
    engine_.fill();
}

void BandController::selectSection(int section)
{
    engine_.selectSection(section);
}

void BandController::setTempoBpm(double bpm)
{
    if (!(bpm > 0.0) || engine_.deviceInfo().sampleRate <= 0.0)
        return;
    bpm_ = bpm;
    engine_.setBandTempo(samplesPerBeat(bpm));
}

int BandController::tapCount() const
{
    const auto estimate = taps_.estimate();
    if (estimate.taps == 0 || engine_.now() - estimate.lastTap > tapRunTimeoutSeconds)
        return 0;
    return estimate.taps;
}

void BandController::analysisFrame(const AnalysisFrame& frame)
{
    const double rate = engine_.deviceInfo().sampleRate;
    if (rate <= 0.0)
        return;
    const double seconds = static_cast<double>(frame.sampleTime) / rate;

    // KeyEstimator intentionally waits for a complete sung note before it can build a
    // reliable key histogram.  The band must not be reduced to drums during that time:
    // use the first stable pitch as a temporary harmonic centre, then replace it with the
    // estimator's key as soon as enough melody is available.  This is only a bootstrap;
    // the provisional key is cleared with the rest of the song state below.
    if (frame.isVoiced() && frame.midiPitch > 0.0 && !provisionalKey_.isValid())
    {
        const int pitchClass = (static_cast<int>(std::lround(frame.midiPitch)) % 12 + 12) % 12;
        provisionalKey_ = { pitchClass, false };
    }
    keys_.process(seconds, frame.isVoiced(), frame.midiPitch, frame.rmsDb);
    sendKeyIfLocked();

    const auto voice = vad_.process(seconds, frame.rmsDb, frame.isVoiced(), frame.periodicity);
    if (voice.calibrated && engine_.inputSource() == AudioEngine::InputSource::microphone)
        engine_.setInputGain(voice.inputGain);
    const auto tempo = tempo_.process(seconds, frame.onsetStrength, frame.isVoiced(), frame.rmsDb);
    if (frame.isVoiced())
    {
        chords_.setKey(currentKey());
        chords_.addPitch(frame.midiPitch, std::max(0.05f, frame.periodicity));
    }
    if (automaticMode_)
        runAutomatic(frame, tempo, voice);
    lastAnalysisSeconds_ = seconds;
}

void BandController::beatTick(const BeatTick& tick)
{
    if (tick.beat == 0 && tick.bar >= 0)
    {
        const auto key = currentKey();
        chords_.setKey(key.isValid() ? key : (automaticMode_ ? accompanimentKey() : key));
        const auto chord = chords_.endBar();
        if (chord.isValid())
            engine_.setBandChord(chord.root, chord.minor);
    }
}

void BandController::runAutomatic(const AnalysisFrame& frame, const TempoEstimator::Result& tempo,
                                  const VoiceActivityDetector::Result& voice)
{
    const auto status = engine_.bandStatus();
    const double rate = engine_.deviceInfo().sampleRate;
    const double seconds = static_cast<double>(frame.sampleTime) / std::max(rate, 1.0);
    const double selectorBpm = tempo.locked ? tempo.bpm : (engine_.style() != nullptr ? engine_.style()->defaultBpm : tempo.bpm);
    const float selectorEnergy = tempo.locked ? frame.rmsDb : -60.0f;
    const auto selected = styleSelector_.process(seconds, selectorBpm, selectorEnergy, voice.active);

    // Style changes are safe while stopped; changing a Style while playing would flush notes,
    // so the current groove stays stable until the next automatic song.
    if (status.state == BandState::stopped && voice.active)
    {
        const std::string wanted = StyleSelector::name(selected);
        if (engine_.style() == nullptr || engine_.style()->name != wanted)
        {
            if (engine_.selectStyle(wanted))
                styleChanged();
        }
    }

    if (status.state == BandState::stopped && voice.active && !autoStarted_ && engine_.style() != nullptr && rate > 0.0)
    {
        const Key key = accompanimentKey();
        const double bpm = engine_.style()->foldTempo(tempo.bpm > 0.0 ? tempo.bpm : engine_.style()->defaultBpm);
        double nowSample = 0.0;
        if (engine_.sampleAtTime(engine_.now(), nowSample))
        {
            engine_.setBandMasterGain(0.0f);
            engine_.startBand(static_cast<std::int64_t>(std::llround(nowSample + 0.08 * rate)),
                              60.0 * rate / bpm, 0, 0, key);
            autoStarted_ = true;
            autoFadingOut_ = false;
            autoFadeGain_ = 0.0f;
            bpm_ = bpm;
        }
    }

    if ((status.state == BandState::waiting || status.state == BandState::playing) && tempo.locked && rate > 0.0)
    {
        const double targetBpm = engine_.style() != nullptr ? engine_.style()->foldTempo(tempo.bpm) : tempo.bpm;
        if (status.bpm <= 0.0 || std::abs(status.bpm - targetBpm) / targetBpm > 0.005)
            engine_.setBandTempo(60.0 * rate / targetBpm);
        bpm_ = targetBpm;
    }

    const double dt = lastAnalysisSeconds_ >= 0.0 ? std::clamp(seconds - lastAnalysisSeconds_, 0.0, 0.1) : 0.0;
    if (autoStarted_ && !autoFadingOut_ && (status.state == BandState::waiting || status.state == BandState::playing))
    {
        autoFadeGain_ = std::min(1.0f, autoFadeGain_ + static_cast<float>(dt / 0.75));
        // Make the arrangement breathe with the singer. A quiet phrase leaves room for
        // the voice; a strong phrase brings the full groove forward without clipping the
        // phone speaker.
        const float vocalEnergy = std::clamp((frame.rmsDb + 48.0f) / 30.0f, 0.0f, 1.0f);
        engine_.setBandMasterGain(autoFadeGain_ * (0.35f + 0.65f * vocalEnergy));
    }
    if (autoStarted_ && voice.stopped && !autoFadingOut_)
    {
        autoFadingOut_ = true;
        engine_.stopBand();
    }
    if (autoFadingOut_)
    {
        autoFadeGain_ = std::max(0.0f, autoFadeGain_ - static_cast<float>(dt / 0.5));
        engine_.setBandMasterGain(autoFadeGain_);
    }
}

void BandController::update()
{
    const auto state = engine_.bandStatus().state;
    if (state == BandState::stopped && lastState_ != BandState::stopped)
    {
        // The song is over: the next one may be in another key.
        keys_.reset();
        sentKey_ = {};
        provisionalKey_ = {};
        tempo_.reset();
        vad_.reset();
        chords_.reset();
        styleSelector_.reset();
        autoStarted_ = false;
        autoFadingOut_ = false;
        autoFadeGain_ = 1.0f;
        engine_.setBandMasterGain(1.0f);
    }
    lastState_ = state;
}

Key BandController::currentKey() const noexcept
{
    const auto estimate = keys_.estimate();
    if (estimate.state == KeyEstimator::State::locked)
        return estimate.key;
    if (sentKey_.isValid())
        return sentKey_;
    if (estimate.best.isValid())
        return estimate.best;
    return provisionalKey_;
}

Key BandController::accompanimentKey() const noexcept
{
    if (const auto key = currentKey(); key.isValid())
        return key;

    // Unvoiced speech has rhythm and energy but no trustworthy pitch class.  C major is
    // only a temporary harmonic centre: a later sung phrase replaces it on a downbeat.
    return { 0, false };
}

void BandController::sendKeyIfLocked()
{
    if (!keys_.isLocked())
        return;
    const Key key = keys_.estimate().key;
    if (key.isValid() && key != sentKey_)
    {
        sentKey_ = key;
        engine_.setBandKey(key);
    }
}

void BandController::lockOrRelisten()
{
    if (keys_.isLocked())
    {
        keys_.reset(); // the band keeps sentKey_ until the estimator locks again
        return;
    }
    if (const auto key = currentKey(); key.isValid())
        setKey(key);
}

void BandController::shiftKey(int semitones)
{
    if (const auto key = currentKey(); key.isValid())
        setKey(key.transposed(semitones));
}

void BandController::toggleRelativeKey()
{
    if (const auto key = currentKey(); key.isValid())
        setKey(key.relative());
}

void BandController::setKey(const Key& key)
{
    if (!key.isValid())
        return;
    keys_.lock(key);
    sendKeyIfLocked();
}

bool BandController::handleMidi(const juce::MidiMessage& message)
{
    if (message.isNoteOn())
    {
        tap(message.getTimeStamp());
        return true;
    }
    if (!message.isController())
        return false;

    const bool down = message.getControllerValue() >= 64;
    switch (message.getControllerNumber())
    {
        case 64: // sustain pedal: a tap when it goes down
        {
            const bool wasDown = std::exchange(pedalDown_, down);
            if (down && !wasDown)
                tap(message.getTimeStamp());
            return true;
        }
        case 80:
            if (down)
                tap(message.getTimeStamp());
            return true;
        case 81:
            if (down)
                startStop();
            return true;
        case 82:
            if (down)
                next();
            return true;
        case 83:
            if (down)
                fill();
            return true;
        default:
            return false;
    }
}

} // namespace lb
