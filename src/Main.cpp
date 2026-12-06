#include "MainComponent.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace
{
class MainWindow final : public juce::DocumentWindow
{
public:
    MainWindow(const juce::String& name, const juce::String& commandLine)
        : DocumentWindow(name,
                         juce::Desktop::getInstance().getDefaultLookAndFeel().findColour(ResizableWindow::backgroundColourId),
                         DocumentWindow::allButtons)
    {
#if JUCE_ANDROID
        // Android uses the compact in-app header.  A native desktop title bar makes the
        // old wide layout appear clipped on portrait screens.
        setUsingNativeTitleBar(false);
        setResizable(false, false);
#else
        setUsingNativeTitleBar(true);
#endif
        auto* content = new MainComponent();
        setContentOwned(content, true);
        content->handleCommandLine(commandLine);
#if JUCE_ANDROID
        setResizable(false, false);
        setFullScreen(true);
#else
        setResizable(true, true);
        centreWithSize(getWidth(), getHeight());
#endif
        setVisible(true);
    }

    void closeButtonPressed() override
    {
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainWindow)
};

class LiveBandApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return JUCE_APPLICATION_NAME_STRING; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise(const juce::String& commandLine) override
    {
#if JUCE_ANDROID
        // AudioDeviceManager requires the Android microphone permission before it
        // opens an input device. Request it before constructing MainComponent so
        // the automatic accompaniment can actually hear the performer.
        juce::RuntimePermissions::request(juce::RuntimePermissions::recordAudio,
                                          [this, commandLine](bool granted) {
                                              juce::ignoreUnused(granted);
                                              mainWindow_ = std::make_unique<MainWindow>(getApplicationName(), commandLine);
                                          });
#else
        mainWindow_ = std::make_unique<MainWindow>(getApplicationName(), commandLine);
#endif
    }

    void shutdown() override
    {
        mainWindow_.reset();
    }

    void systemRequestedQuit() override
    {
        quit();
    }

private:
    std::unique_ptr<MainWindow> mainWindow_;
};
} // namespace

START_JUCE_APPLICATION(LiveBandApplication)
