#pragma once

#include <juce_audio_devices/juce_audio_devices.h>

namespace lb
{

inline constexpr double preferredSampleRate = 48000.0;
inline constexpr int preferredBufferSize = 128;

// Opens an audio device. Saved settings are restored when they still work. Otherwise the
// lowest-latency Windows driver that opens is used: ASIO first, then WASAPI exclusive mode,
// then WASAPI low-latency shared mode, then the system default. The setup tries 64, 128 and
// 256 samples in that order; a driver may pick the nearest supported value.
// Returns an error message, or an empty string on success.
juce::String openAudioDevice(juce::AudioDeviceManager& deviceManager, const juce::XmlElement* savedState);

} // namespace lb
