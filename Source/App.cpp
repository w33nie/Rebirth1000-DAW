// MzDebirth - Created by Simon Moscrop
// Free software under the GNU AGPL v3; see LICENSE.

#include "Processor.h"
#include "UI/Look.h"

#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

//
// THE APP: JUCE's standalone one - the same window, the same audio settings - but closing
// asks. JUCE's own saves the rack as it stands whenever the window closes, so the next time
// the app opens, there it is, changes and all, saved or not. Here the panel asks first, if
// anything has changed since the rack was saved: and only a rack that was saved, or that
// has nothing unsaved in it, is what the app opens with next time.
//
namespace
{
    // THE DEFAULT AUDIO DEVICE ON A RASPBERRY PI
    // With no USB sound card attached, the Pi's HDMI output is the one that works. ALSA names
    // it "vc4-hdmi-1, MAI PCM i2s-hifi-0" - the number follows the HDMI port, so this is a
    // wildcard rather than that exact string. JUCE matches it case-insensitively as a wildcard
    // (AudioDeviceManager::initialiseDefault), and ONLY when there is no saved audio setup: it
    // picks the device on a first run and never overrides a device the player has chosen. A
    // pattern matching nothing falls back to the normal default, so this cannot strand anyone.
    juce::String preferredDefaultDevice()
    {
       #if JUCE_LINUX || JUCE_BSD
        return "vc4-hdmi*";
       #else
        return {};
       #endif
    }

    class Window final : public juce::StandaloneFilterWindow, private juce::MenuBarModel
    {
    public:
        using StandaloneFilterWindow::StandaloneFilterWindow;

        void configureDesktop()
        {
            // The standalone wrapper puts Options inside its custom title bar.
            for (auto* child : getChildren())
                if (auto* b = dynamic_cast<juce::TextButton*>(child); b && b->getButtonText() == "Options")
                    b->setVisible(false);
            setUsingNativeTitleBar(true);
            setTitleBarButtonsRequired(juce::DocumentWindow::allButtons, false);
            setMenuBar(this, 22);
        }

        ~Window() override { setMenuBar(nullptr); }
        juce::StringArray getMenuBarNames() override { return {"Options"}; }
        juce::PopupMenu getMenuForIndex(int, const juce::String&) override
        {
            juce::PopupMenu menu;
            menu.addItem(1, "Audio/MIDI Settings...");
            menu.addItem(5, "Keyboard Shortcuts...");
            menu.addSeparator();
            menu.addItem(2, "Save current state...");
            menu.addItem(3, "Load a saved state...");
            menu.addSeparator();
            menu.addItem(4, "Reset to default state");
            return menu;
        }
        void menuItemSelected(int result, int) override
        {
            if (result == 5)
            {
                if (auto* p = dynamic_cast<RebirthProcessor*>(getAudioProcessor()))
                    shortcuts::showEditor(p->keyboardShortcuts, this);
            }
            else handleMenuResult(result);
        }

        void closeButtonPressed() override
        {
            auto* processor = dynamic_cast<RebirthProcessor*>(getAudioProcessor());
            auto quit = [this] (bool keep)
            {
                if (keep) pluginHolder->savePluginState();   // the rack to reopen with
                juce::JUCEApplicationBase::quit();
            };

            if (processor != nullptr && processor->onCloseRequested)
                processor->onCloseRequested(quit);
            else
                quit(true);
        }
    };

    class App final : public juce::JUCEApplication
    {
    public:
        App()
        {
            juce::PropertiesFile::Options options;
            // Keep the legacy settings filename so upgrades retain audio/MIDI devices,
            // window state and the last rack without copying or deleting user data.
            options.applicationName     = "MzDebirth";
            options.filenameSuffix      = ".settings";
            options.osxLibrarySubFolder = "Application Support";
           #if JUCE_LINUX || JUCE_BSD
            options.folderName          = "~/.config";
           #else
            options.folderName          = "";
           #endif
            properties.setStorageParameters(options);   // where JUCE's own app keeps it, so nothing moves
        }

        const juce::String getApplicationName() override    { return JucePlugin_Name; }
        const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
        bool moreThanOneInstanceAllowed() override          { return true; }
        void anotherInstanceStarted(const juce::String&) override {}

        void initialise(const juce::String&) override
        {
            const bool firstRun = properties.getUserSettings()->getXmlValue("audioSetup") == nullptr;

            Look::setMenuColours(juce::LookAndFeel::getDefaultLookAndFeel());
            auto scheme = windowLook.getCurrentColourScheme();
            scheme.setUIColour(juce::LookAndFeel_V4::ColourScheme::widgetBackground, colours::menuBackground);
            scheme.setUIColour(juce::LookAndFeel_V4::ColourScheme::defaultText, colours::menuText);
            windowLook.setColourScheme(scheme);
            windowLook.setColour(juce::TextButton::buttonColourId, colours::menuBackground);
            windowLook.setColour(juce::TextButton::textColourOffId, colours::menuText);
            window = std::make_unique<Window>(getApplicationName(),
                colours::menuBackground,
                std::make_unique<juce::StandalonePluginHolder>(properties.getUserSettings(), false, preferredDefaultDevice(),
                                                               nullptr, juce::Array<juce::StandalonePluginHolder::PluginInOuts>(),
                                                               false));
            window->setLookAndFeel(&windowLook);
            window->setColour(juce::DocumentWindow::textColourId, colours::menuText);
            if (firstRun) shortenBuffer(window->pluginHolder->deviceManager);
            window->configureDesktop();
            window->setVisible(true);
            window->restoreWindowStateFromString(properties.getUserSettings()->getValue("desktopWindowState"));
        }

        //
        // A KEYBOARD'S LATENCY
        // A note played waits a buffer to be heard, and the drivers' defaults are long ones - ten
        // milliseconds, felt under the fingers. On a first run, with no audio setup saved, the
        // buffer is the one nearest 256 samples the device offers; never longer than the default,
        // and never over a buffer the player has chosen. Not on Linux: a Pi's HDMI wants its own.
        //
        // Windows' shared mode keeps its ten milliseconds whatever is asked, so on Windows the
        // same output is opened in its Low Latency Mode - still shared with other programs -
        // unless that will not open, when it stays as it was.
        //
        static void shortenBuffer(juce::AudioDeviceManager& devices)
        {
           #if ! (JUCE_LINUX || JUCE_BSD)
           #if JUCE_WINDOWS
            const auto shared = devices.getCurrentAudioDeviceType();
            if (shared == "Windows Audio")
            {
                const auto output = devices.getAudioDeviceSetup().outputDeviceName;
                devices.setCurrentAudioDeviceType("Windows Audio (Low Latency Mode)", true);

                auto setup = devices.getAudioDeviceSetup();
                if (output.isNotEmpty() && setup.outputDeviceName != output)
                {
                    setup.outputDeviceName = output;   // the same speakers, if this mode has them
                    devices.setAudioDeviceSetup(setup, true);
                }
                if (devices.getCurrentAudioDevice() == nullptr)
                    devices.setCurrentAudioDeviceType(shared, true);
            }
           #endif

            auto* device = devices.getCurrentAudioDevice();
            if (device == nullptr) return;

            auto setup = devices.getAudioDeviceSetup();
            int best = device->getCurrentBufferSizeSamples();
            for (int size : device->getAvailableBufferSizes())
                if (std::abs(size - 256) < std::abs(best - 256) && size <= device->getCurrentBufferSizeSamples())
                    best = size;

            if (best != setup.bufferSize)
            {
                setup.bufferSize = best;
                devices.setAudioDeviceSetup(setup, true);
            }
           #else
            juce::ignoreUnused(devices);
           #endif
        }

        void shutdown() override
        {
            if (window) properties.getUserSettings()->setValue("desktopWindowState", window->getWindowStateAsString());
            window = nullptr;
            properties.saveIfNeeded();
        }

        // quitting from the system - the Mac's menu, a log-off - is the window closing
        void systemRequestedQuit() override
        {
            if (window != nullptr) window->closeButtonPressed();
            else                   quit();
        }

    private:
        juce::ApplicationProperties properties;
        Look windowLook;
        std::unique_ptr<Window> window;
    };
}

juce::JUCEApplicationBase* juce_CreateApplication();
juce::JUCEApplicationBase* juce_CreateApplication() { return new App(); }
