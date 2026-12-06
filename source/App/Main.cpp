// RadioMic — standalone low-latency microphone processor.
// Phase 0: minimal JUCE application that opens a basic window.
//
// Architecture notes (docs/architecture.md §4):
//   - The DSP engine is independent of UI and audio-device code.
//   - The audio callback must never allocate, block, lock, or perform I/O.
// Phase 0 intentionally wires up no audio; see docs/plan.md Phase 1+.

#include <juce_gui_basics/juce_gui_basics.h>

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
        setContentOwned(new ContentComponent(), true);
        centreWithSize(640, 480);
        setResizable(true, true);
        setVisible(true);
    }

    void closeButtonPressed() override
    {
        // Standalone app: closing the window quits. No audio thread is
        // running in Phase 0, so there is nothing to stop safely here.
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    class ContentComponent final : public juce::Component
    {
    public:
        ContentComponent()
        {
            addAndMakeVisible(label);
            label.setText("RadioMic — Phase 0", juce::dontSendNotification);
            label.setJustificationType(juce::Justification::centred);
            label.setFont(juce::FontOptions(20.0f));
        }

        void resized() override { label.setBounds(getLocalBounds()); }

    private:
        juce::Label label;
    };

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

    void shutdown() override { mainWindow.reset(); }

    void systemRequestedQuit() override { quit(); }

    void anotherInstanceStarted(const juce::String&) override {}

private:
    std::unique_ptr<MainWindow> mainWindow;
};

// JUCE application entry point.
START_JUCE_APPLICATION(RadioMicApplication)
