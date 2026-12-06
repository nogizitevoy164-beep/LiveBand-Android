#include "audio/VoiceActivityDetector.h"
#include "music/ChordEngine.h"
#include "music/StyleSelector.h"
#include "music/TempoEstimator.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <cmath>

TEST_CASE("TempoEstimator locks a vocal onset grid and follows it slowly")
{
    lb::TempoEstimator estimator;
    estimator.reset();
    lb::TempoEstimator::Result result;
    constexpr double period = 60.0 / 100.0;
    for (int i = 0; i < 700; ++i)
    {
        const double seconds = i * 0.008;
        const double phase = std::fmod(seconds - 0.2, period);
        const bool onset = phase < 0.008 && seconds >= 0.2;
        result = estimator.process(seconds, onset ? 1.0f : 0.0f, true, -12.0f);
    }
    CHECK(result.locked);
    CHECK(result.bpm == Catch::Approx(100.0).margin(2.0));
}

TEST_CASE("VoiceActivityDetector calibrates, opens, and releases after silence")
{
    lb::VoiceActivityDetector vad;
    vad.reset();
    for (int i = 0; i < 220; ++i)
        vad.process(i * 0.008, -60.0f, false, 0.0f);
    auto active = vad.process(1.8, -16.0f, true, 0.9f);
    for (int i = 1; i < 20 && !active.active; ++i)
        active = vad.process(1.8 + i * 0.008, -16.0f, true, 0.9f);
    CHECK(active.active);
    CHECK(active.started);
    bool released = false;
    auto stopped = active;
    for (int i = 1; i < 500; ++i)
    {
        stopped = vad.process(1.8 + i * 0.008, -60.0f, false, 0.0f);
        released = released || stopped.stopped;
    }
    CHECK(released);
    CHECK_FALSE(stopped.active);
}

TEST_CASE("VoiceActivityDetector opens for energetic unpitched speech")
{
    lb::VoiceActivityDetector vad;
    vad.reset();
    for (int i = 0; i < 220; ++i)
        vad.process(i * 0.008, -60.0f, false, 0.0f);

    lb::VoiceActivityDetector::Result result;
    for (int i = 0; i < 30 && !result.active; ++i)
        result = vad.process(1.8 + i * 0.008, -18.0f, false, 0.1f);

    CHECK(result.active);
    CHECK(result.started);
}

TEST_CASE("ChordEngine chooses the tonic from a diatonic sung bar")
{
    lb::ChordEngine engine;
    engine.setKey({ 0, false });
    for (const double midi : { 60.0, 64.0, 67.0, 60.0, 64.0, 67.0 })
        engine.addPitch(midi);
    const auto chord = engine.endBar();
    CHECK(chord.isValid());
    CHECK(chord.root == 0);
    CHECK_FALSE(chord.minor);
}

TEST_CASE("StyleSelector has hysteresis around tempo and energy")
{
    lb::StyleSelector selector;
    selector.reset();
    CHECK(selector.process(0.0, 72.0, -30.0f, true) == lb::StyleKind::pop);
    CHECK(selector.process(2.1, 72.0, -30.0f, true) == lb::StyleKind::ballad);
    CHECK(selector.process(2.2, 140.0, -30.0f, true) == lb::StyleKind::ballad);
    CHECK(selector.process(4.4, 140.0, -30.0f, true) == lb::StyleKind::rock);
}
