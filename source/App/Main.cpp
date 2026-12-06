// RadioMic — standalone low-latency microphone processor.
// Phase 1: minimal JUCE application + audio engine + device service +
// safe pass-through monitoring + metering. Minimal UI; full UI is Phase 10.
//
// Architecture notes (docs/architecture.md §4):
//   - The DSP engine is independent of UI and audio-device code. (Phase 1 has
//     no DSP; safe pass-through only. DSP chain is Phase 2+.)
//   - The audio callback must never allocate, block, lock, or perform I/O.
//   - Output monitoring is opt-in; master mute; no unexpected monitoring.

#include <juce_gui_basics/juce_gui_basics.h>

#include "UI/Phase1Component.h"

namespace
{

class MainWindow final : public juce::DocumentWindow
{
public:
    explicit MainWindow(const juce::String& name)
        : juce::DocumentWindow(name,
                               juce::Desktop::getInstance().getDefaultLookAndFeel()
                                   .findColour(juce::ResizableWindow::backgroundColourId),
                               juce::DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar(true);
        // Phase 1 component: explicit device selection, safe monitoring, meters.
        setContentOwned(new radiomic::Phase1Component(), true);
        centreWithSize(760, 560);
        setResizable(true, true);
        setVisible(true);
    }

    void closeButtonPressed() override
    {
        // Safe quit. Phase1Component stops audio + removes callback in dtor.
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainWindow)
};

} // namespace

class RadioMicApplication final : public juce::JUCEApplication
{
public:
    RadioMicApplication() = default;

    const juce::String getApplicationName() override { return "RadioMic"; }
    const juce::String getApplicationVersion() override { return "0.1.0"; }
    bool moreThanOneInstanceAllowed() override { return true; }

    void initialise(const juce::String&) override
    {
        mainWindow = std::make_unique<MainWindow>(getApplicationName());
    }

    void shutdown() override
    {
        // Safe shutdown: destroy window -> Phase1Component stops audio.
        mainWindow.reset();
    }

    void systemRequestedQuit() override { quit(); }

    void anotherInstanceStarted(const juce::String&) override {}

private:
    std::unique_ptr<MainWindow> mainWindow;
};

// JUCE application entry point.
START_JUCE_APPLICATION(RadioMicApplication)
