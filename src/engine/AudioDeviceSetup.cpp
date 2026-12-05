#include "engine/AudioDeviceSetup.h"

namespace lb
{
namespace
{
constexpr int numInputChannels = 1; // the headset mic; more can be enabled in the settings dialog
constexpr int numOutputChannels = 2;

bool requestPreferredFormat(juce::AudioDeviceManager& deviceManager, int bufferSize)
{
    auto setup = deviceManager.getAudioDeviceSetup();
    setup.sampleRate = preferredSampleRate;
    setup.bufferSize = bufferSize;
    return deviceManager.setAudioDeviceSetup(setup, true).isEmpty()
           && deviceManager.getCurrentAudioDevice() != nullptr;
}

bool tryDeviceType(juce::AudioDeviceManager& deviceManager, const juce::String& typeName)
{
    bool available = false;
    for (auto* type : deviceManager.getAvailableDeviceTypes())
        available = available || type->getTypeName() == typeName;

    if (!available)
        return false;

    deviceManager.setCurrentAudioDeviceType(typeName, true);
    if (deviceManager.getCurrentAudioDevice() == nullptr)
        return false;

    for (const int bufferSize : { 64, preferredBufferSize, 256 })
        if (requestPreferredFormat(deviceManager, bufferSize))
            return true;
    return false;
}
} // namespace

juce::String openAudioDevice(juce::AudioDeviceManager& deviceManager, const juce::XmlElement* savedState)
{
    if (savedState != nullptr)
    {
        const auto error = deviceManager.initialise(numInputChannels, numOutputChannels, savedState, false);
        if (error.isEmpty() && deviceManager.getCurrentAudioDevice() != nullptr)
            return {};
    }

    deviceManager.initialiseWithDefaultDevices(numInputChannels, numOutputChannels);

    for (const auto* typeName : { "ASIO", "Windows Audio (Exclusive Mode)", "Windows Audio (Low Latency Mode)" })
        if (tryDeviceType(deviceManager, typeName))
            return {};

    // Nothing better opened (or this is not Windows): go back to the system default.
    const auto error = deviceManager.initialiseWithDefaultDevices(numInputChannels, numOutputChannels);
    if (deviceManager.getCurrentAudioDevice() == nullptr)
        return error.isNotEmpty() ? error : juce::String("No audio device could be opened.");

    requestPreferredFormat(deviceManager, preferredBufferSize);
    return {};
}

} // namespace lb
