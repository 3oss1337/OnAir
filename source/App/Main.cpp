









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
        
        setContentOwned(new radiomic::Phase1Component(), true);
        centreWithSize(760, 560);
        setResizable(true, true);
        setVisible(true);
    }

    void closeButtonPressed() override
    {
        
        juce::JUCEApplication::getInstance()->systemRequestedQuit();
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainWindow)
};

} 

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
        
        mainWindow.reset();
    }

    void systemRequestedQuit() override { quit(); }

    void anotherInstanceStarted(const juce::String&) override {}

private:
    std::unique_ptr<MainWindow> mainWindow;
};


START_JUCE_APPLICATION(RadioMicApplication)
