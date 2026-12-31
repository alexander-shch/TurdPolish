#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#include <BinaryData.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <functional>
#include "PluginProcessor.h"
#include "WindowsTray.h"
#include "StandaloneRouting.h"
#include "MicProfiles.h"
#include "WindowsDefaultMic.h"
#include "StandaloneMonitorControl.h"
#include "SessionPreviewQueue.h"
#include "StandalonePreferences.h"
#include "Parameters.h"
#include "FactoryPresets.h"
#include "PresetCatalog.h"

namespace
{
class TurdPolishPluginHolder final : public juce::StandalonePluginHolder
{
public:
    TurdPolishPluginHolder (juce::PropertySet* settings, std::function<void()> onPluginReset)
        : StandalonePluginHolder (settings, false), pluginReset (std::move (onPluginReset))
    {
        // This flag controls JUCE's banner and checkbox. Its audio callback
        // still checks the separate input mute.
        processorHasPotentialFeedbackLoop = false;
    }

    void createPlugin() override
    {
        StandalonePluginHolder::createPlugin();
        processorHasPotentialFeedbackLoop = false;
        if (pluginReset) pluginReset();
    }

private:
    std::function<void()> pluginReset;
};

class TurdPolishWindow final : public juce::StandaloneFilterWindow
{
public:
    TurdPolishWindow (juce::PropertySet* settings, std::function<void()> hide,
                      std::function<void()> close, std::function<void()> pluginReset)
        : StandaloneFilterWindow ("TurdPolish", juce::Colour (0xff141517),
                                  std::make_unique<TurdPolishPluginHolder> (settings, std::move (pluginReset))),
          hideWindow (std::move (hide)), requestClose (std::move (close))
    {
        setIcon (juce::ImageFileFormat::loadFrom (BinaryData::TurdPolishTray_png,
                                                  BinaryData::TurdPolishTray_pngSize));
    }

    void closeButtonPressed() override
    {
        if (requestClose) requestClose();
        else hideWindow();
    }

    void minimisationStateChanged (bool minimised) override
    {
        if (minimised) hideWindow();
    }

private:
    std::function<void()> hideWindow;
    std::function<void()> requestClose;
};

struct SignalCheckSnapshot
{
    juce::String inputDevice, outputDevice;
    float inputDb = -120.0f, outputDb = -120.0f;
    bool audioInputMuted = false, micMuted = false, cableRoute = false;
};

class SignalCheckPanel final : public juce::Component, private juce::Timer
{
public:
    SignalCheckPanel (std::function<SignalCheckSnapshot()> readStatus,
                      std::function<void (juce::Component&)> setUpCable)
        : readStatus (std::move (readStatus)), setUpCable (std::move (setUpCable))
    {
        setSize (560, 500);
        routeButton.setButtonText ("Set up VB-CABLE");
        routeButton.setTooltip ("Connect TurdPolish to the virtual microphone.");
        routeButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xfff47721));
        routeButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xffff8c38));
        routeButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff17191b));
        routeButton.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff17191b));
        routeButton.onClick = [this]
        {
            if (this->setUpCable) this->setUpCable (routeButton);
            refresh();
        };
        addAndMakeVisible (routeButton);
        startTimerHz (8);
        refresh();
    }

    void paint (juce::Graphics& g) override
    {
        const auto bg = juce::Colour (0xff11171b);
        const auto card = juce::Colour (0xff192126);
        const auto border = juce::Colour (0xff29363d);
        const auto white = juce::Colour (0xfff4f5f6);
        const auto secondary = juce::Colour (0xffb5c0c5);
        const auto dim = juce::Colour (0xff7f9098);
        const auto orange = juce::Colour (0xffff842e);
        const auto green = juce::Colour (0xff35d5b6);
        const auto amber = juce::Colour (0xffffb44c);
        g.fillAll (bg);

        g.setColour (white);
        g.setFont (juce::Font (juce::FontOptions (22.0f, juce::Font::bold)));
        g.drawText ("Signal check", 22, 18, getWidth() - 44, 30, juce::Justification::centredLeft);
        g.setColour (secondary);
        g.setFont (juce::Font (juce::FontOptions (12.0f)));
        g.drawText ("Follow your microphone from TurdPolish to the app that records it.",
                    22, 50, getWidth() - 44, 22, juce::Justification::centredLeft);

        const auto inputStatusColour = snapshot.audioInputMuted ? amber
            : snapshot.inputDb > -70.0f ? green : dim;
        const auto inputStatus = snapshot.audioInputMuted ? "Microphone input is muted"
            : snapshot.inputDb > -70.0f ? "Microphone signal detected" : "Speak to check the input";
        drawMeterCard (g, { 20, 82, getWidth() - 40, 100 }, card, border, white, secondary, dim,
                       "1  TURDPOLISH INPUT", deviceLabel (snapshot.inputDevice, "No input selected"),
                       snapshot.inputDb, inputStatus, inputStatusColour, green, orange);

        const auto outputStatusColour = snapshot.micMuted ? amber
            : snapshot.inputDb > -70.0f && snapshot.outputDb > -78.0f ? green
            : snapshot.inputDb > -70.0f ? amber : dim;
        const auto outputStatus = snapshot.micMuted ? "Mic output is muted"
            : snapshot.inputDb > -70.0f && snapshot.outputDb > -78.0f ? "Processed signal is flowing"
            : snapshot.inputDb > -70.0f ? "Input detected" + juce::String::fromUTF8 (" \xC2\xB7 ") + "output is quiet; check the gate"
            : "Waiting for microphone signal";
        const auto routeText = snapshot.cableRoute ? "VB-CABLE route active" : "VB-CABLE is not the selected output";
        drawMeterCard (g, { 20, 192, getWidth() - 40, 100 }, card, border, white, secondary, dim,
                       "2  PROCESSED TURDPOLISH OUTPUT",
                       deviceLabel (snapshot.outputDevice, "No output selected") + juce::String::fromUTF8 ("  \xC2\xB7  ") + routeText,
                       snapshot.outputDb, outputStatus, outputStatusColour, green, orange);

        const juce::Rectangle<int> receiver (20, 302, getWidth() - 40, 96);
        g.setColour (card);
        g.fillRoundedRectangle (receiver.toFloat(), 12.0f);
        g.setColour (border);
        g.drawRoundedRectangle (receiver.toFloat().reduced (0.5f), 12.0f, 1.0f);
        g.setColour (orange);
        g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
        g.drawText ("3  IN DISCORD, RECORDER OR ANOTHER APP", receiver.getX() + 14,
                    receiver.getY() + 10, receiver.getWidth() - 28, 17, juce::Justification::centredLeft);
        g.setColour (white);
        g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
        g.drawText ("Select CABLE Output (VB-Audio Virtual Cable) as the microphone.",
                    receiver.getX() + 14, receiver.getY() + 33, receiver.getWidth() - 28, 22,
                    juce::Justification::centredLeft, true);
        g.setColour (secondary);
        g.setFont (juce::Font (juce::FontOptions (11.5f)));
        g.drawText ("TurdPolish sends audio to CABLE Input. This check can confirm TurdPolish's meters and route,"
                    " but the receiving app's selected device must be checked there.",
                    receiver.getX() + 14, receiver.getY() + 57, receiver.getWidth() - 28, 31,
                    juce::Justification::centredLeft, true);

        g.setColour (snapshot.cableRoute ? green : amber);
        g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
        const juce::String footer = snapshot.cableRoute
            ? "TurdPolish is routed to VB-CABLE. Start speaking and watch both meters."
            : "Use Set up VB-CABLE, or choose CABLE Input in Options -> Audio/MIDI Settings.";
        g.drawFittedText (footer, 22, 406, getWidth() - 44, 28, juce::Justification::centredLeft, 2);
    }

    void resized() override
    {
        routeButton.setBounds (getWidth() - 190, getHeight() - 48, 168, 32);
    }

private:
    static juce::String deviceLabel (const juce::String& name, const juce::String& fallback)
    {
        return name.isNotEmpty() ? name : fallback;
    }

    static juce::String levelText (float db)
    {
        return ! std::isfinite (db) || db <= -119.0f ? "-inf dBFS" : juce::String (db, 1) + " dBFS";
    }

    static void drawMeterCard (juce::Graphics& g, juce::Rectangle<int> bounds,
                               juce::Colour card, juce::Colour border, juce::Colour text,
                               juce::Colour secondary, juce::Colour dim,
                               const juce::String& title, const juce::String& device,
                               float db, const juce::String& status, juce::Colour statusColour,
                               juce::Colour meterColour, juce::Colour hotColour)
    {
        g.setColour (card);
        g.fillRoundedRectangle (bounds.toFloat(), 12.0f);
        g.setColour (border);
        g.drawRoundedRectangle (bounds.toFloat().reduced (0.5f), 12.0f, 1.0f);
        g.setColour (text);
        g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
        g.drawText (title, bounds.getX() + 14, bounds.getY() + 9, bounds.getWidth() - 170, 17,
                    juce::Justification::centredLeft);
        g.setColour (statusColour);
        g.drawText (status, bounds.getRight() - 205, bounds.getY() + 9, 190, 17,
                    juce::Justification::centredRight, true);
        g.setColour (secondary);
        g.setFont (juce::Font (juce::FontOptions (12.0f)));
        g.drawFittedText (device, bounds.getX() + 14, bounds.getY() + 29,
                          bounds.getWidth() - 28, 20, juce::Justification::centredLeft, 1);

        const auto meter = juce::Rectangle<float> ((float) bounds.getX() + 14.0f,
            (float) bounds.getY() + 63.0f, (float) bounds.getWidth() - 92.0f, 10.0f);
        g.setColour (juce::Colour (0xff0e1418));
        g.fillRoundedRectangle (meter, 5.0f);
        const float amount = db <= -119.0f || ! std::isfinite (db)
            ? 0.0f : juce::jlimit (0.0f, 1.0f, (db + 72.0f) / 72.0f);
        g.setColour (db > -9.0f ? hotColour : meterColour);
        if (amount > 0.0f) g.fillRoundedRectangle (meter.withWidth (meter.getWidth() * amount), 5.0f);
        g.setColour (secondary);
        g.setFont (juce::Font (juce::FontOptions (10.5f)));
        g.drawText (levelText (db), bounds.getRight() - 72, bounds.getY() + 59, 60, 18,
                    juce::Justification::centredRight);
        g.setColour (dim);
        g.drawText ("-72", (int) meter.getX(), bounds.getBottom() - 15, 30, 12,
                    juce::Justification::centredLeft);
        g.drawText ("0 dBFS", (int) meter.getRight() - 42, bounds.getBottom() - 15, 42, 12,
                    juce::Justification::centredRight);
    }

    void refresh()
    {
        if (readStatus) snapshot = readStatus();
        repaint();
    }

    void timerCallback() override { refresh(); }

    std::function<SignalCheckSnapshot()> readStatus;
    std::function<void (juce::Component&)> setUpCable;
    SignalCheckSnapshot snapshot;
    juce::TextButton routeButton;
};

class TurdPolishTray final : public WindowsTrayIcon
{
public:
    using PresetPins = std::array<juce::String, 2>;
    std::function<void()> showWindow, setup, audioSettings, renameMicrophone, quit, toggleMute;
    std::function<void (juce::String, juce::String)> switchPinnedPresets;
    std::function<juce::String()> getCurrentPresetName;
    std::function<void()> saveSettings;
    std::function<void (PresetPins)> onPinnedPresetSlotsChanged;

    TurdPolishTray ()
    {
        onLeftClick = [this] { if (showWindow) showWindow(); };
        onRightClick = [this] { showMenu(); };
        onHotkey = [this] (int id)
        {
            if (id == shortcuts[0].registration && toggleMute) toggleMute();
            if (id == shortcuts[1].registration && showWindow)
            {
                focusForMenu();
                showWindow();
            }
            if (id == shortcuts[2].registration && switchPinnedPresets)
                switchPinnedPresets (presetPins[0], presetPins[1]);
        };
    }

    ~TurdPolishTray() override
    {
        for (const auto& shortcut : shortcuts) unregisterHotkey (shortcut.registration);
    }

    void initialiseShortcuts (juce::PropertySet* userSettings)
    {
        settings = userSettings;
        if (settings != nullptr)
        {
            const auto legacyId = [] (int sound)
            {
                const int factory = sound == 1 ? 1 : sound == 2 ? 4 : 3;
                return turdpolish::factoryPresetId (factory);
            };
            presetPins[0] = settings->getValue ("presetSwitchFirst",
                legacyId (settings->getIntValue ("soundSwitchFirst", 0)));
            presetPins[1] = settings->getValue ("presetSwitchSecond",
                legacyId (settings->getIntValue ("soundSwitchSecond", 2)));
            if (presetPins[0] == presetPins[1]) presetPins[1] = turdpolish::factoryPresetId (4);
        }
        for (size_t i = 0; i < shortcuts.size(); ++i)
        {
            auto& shortcut = shortcuts[i];
            const auto saved = settings != nullptr ? settings->getIntValue (shortcut.property, (int) shortcut.key)
                                                    : (int) shortcut.key;
            if (saved == 0 || isShortcutKey ((UINT) saved)) shortcut.key = (UINT) saved;
            setShortcut (i, shortcut.key);
        }
    }

    void showShortcutMenu (juce::Component& anchor)
    {
        auto menu = makeShortcutMenu();
        juce::WeakReference<TurdPolishTray> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anchor), [safe] (int choice)
        {
            if (safe != nullptr) safe->handleShortcutChoice (choice);
        });
    }

    PresetPins getPresetPins() const { return presetPins; }

    void setPresetPinsFromEditor (PresetPins pins)
    {
        presetPins = std::move (pins);
        persistPresetPins();
    }

private:
    static constexpr int firstShortcutItem = 20;
    static constexpr int firstPresetPinItem = 30;
    struct Shortcut
    {
        const char* name;
        const char* property;
        UINT key;
        int registration = 0;
    };

    static bool isShortcutKey (UINT key)
    {
        return (key >= VK_F1 && key <= VK_F11) || (key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9');
    }

    static juce::String presetDisplayName (const juce::String& id)
    {
        if (id.startsWith ("factory:"))
        {
            const int index = id.substring (8).getIntValue();
            if (juce::isPositiveAndBelow (index, (int) turdpolish::factoryPresets().size()))
                return turdpolish::factoryPresets()[(size_t) index].name;
        }
        else if (id.startsWith ("user:"))
        {
            const juce::File file (id.substring (5));
            return file.existsAsFile() ? file.getFileNameWithoutExtension()
                                       : "Missing user preset";
        }
        return "Preset unavailable";
    }

    void persistPresetPins()
    {
        if (settings != nullptr)
        {
            settings->setValue ("presetSwitchFirst", presetPins[0]);
            settings->setValue ("presetSwitchSecond", presetPins[1]);
        }
        if (saveSettings) saveSettings();
    }

    static juce::String keyName (UINT key)
    {
        if (key == 0) return "Off";
        if (key >= VK_F1 && key <= VK_F11) return "Ctrl+Alt+F" + juce::String ((int) (key - VK_F1 + 1));
        return "Ctrl+Alt+" + juce::String::charToString ((juce::juce_wchar) key);
    }

    bool setShortcut (size_t index, UINT key)
    {
        auto& shortcut = shortcuts[index];
        if (key == shortcut.key && shortcut.registration != 0) return true;

        const int firstId = 100 + (int) index;
        const int newId = shortcut.registration == firstId ? firstId + 10 : firstId;
        // Keep the existing binding if Windows rejects the replacement.
        if (key != 0 && ! registerHotkey (newId, MOD_CONTROL | MOD_ALT, key)) return false;
        unregisterHotkey (shortcut.registration);
        shortcut.key = key;
        shortcut.registration = key == 0 ? 0 : newId;
        return true;
    }

    void editShortcut (size_t index)
    {
        juce::Array<UINT> keys { 0 };
        for (UINT key = VK_F1; key <= VK_F11; ++key) keys.add (key);
        for (UINT key = 'A'; key <= 'Z'; ++key) keys.add (key);
        for (UINT key = '0'; key <= '9'; ++key) keys.add (key);
        juce::StringArray labels;
        for (UINT key : keys) labels.add (keyName (key));

        if (showWindow) showWindow();
        auto* dialog = new juce::AlertWindow ("Keyboard shortcut", shortcuts[index].name,
                                              juce::MessageBoxIconType::NoIcon);
        dialog->addComboBox ("key", labels, "Shortcut");
        dialog->getComboBoxComponent ("key")->setSelectedItemIndex (keys.indexOf (shortcuts[index].key));
        dialog->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
        dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::WeakReference<TurdPolishTray> safe (this);
        juce::Component::SafePointer<juce::AlertWindow> safeDialog (dialog);
        dialog->enterModalState (true, juce::ModalCallbackFunction::create (
            [safe, safeDialog, index, keys] (int result)
            {
                if (safe == nullptr || safeDialog == nullptr || result != 1) return;
                const int selected = safeDialog->getComboBoxComponent ("key")->getSelectedItemIndex();
                if (! juce::isPositiveAndBelow (selected, keys.size())) return;
                const auto key = keys[selected];
                if (safe->setShortcut (index, key))
                {
                    if (safe->settings != nullptr)
                        safe->settings->setValue (safe->shortcuts[index].property, (int) key);
                }
                else
                    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                        "Keyboard shortcut unavailable", keyName (key) + " is already in use or reserved by Windows.");
            }), true);
    }

    juce::PopupMenu makeShortcutMenu() const
    {
        juce::PopupMenu menu;
        for (size_t i = 0; i < shortcuts.size(); ++i)
        {
            const auto& shortcut = shortcuts[i];
            auto label = juce::String (shortcut.name) + "  (" + keyName (shortcut.key);
            if (shortcut.key != 0 && shortcut.registration == 0) label += ", unavailable";
            menu.addItem (firstShortcutItem + (int) i, label + ")");
        }
        menu.addSeparator();
        const auto active = getCurrentPresetName ? getCurrentPresetName() : juce::String ("Unknown");
        menu.addItem (29, "Current preset: " + active, false);
        menu.addItem (firstPresetPinItem, "First preset: " + presetDisplayName (presetPins[0]));
        menu.addItem (firstPresetPinItem + 1, "Second preset: " + presetDisplayName (presetPins[1]));
        return menu;
    }

    void handleShortcutChoice (int choice)
    {
        const int index = choice - firstShortcutItem;
        if (juce::isPositiveAndBelow (index, (int) shortcuts.size())) editShortcut ((size_t) index);
        else if (choice == firstPresetPinItem || choice == firstPresetPinItem + 1)
            editPresetPin ((size_t) (choice - firstPresetPinItem));
    }

    void editPresetPin (size_t index)
    {
        constexpr int factoryBase = 400, userBase = 500;
        juce::PopupMenu menu;
        std::vector<std::pair<int, juce::String>> choices;
        menu.addSectionHeader ("Factory presets");
        const auto& factories = turdpolish::factoryPresets();
        for (int i = 0; i < (int) factories.size(); ++i)
        {
            const auto id = turdpolish::factoryPresetId (i);
            menu.addItem (factoryBase + i, factories[(size_t) i].name, true, presetPins[index] == id);
            choices.emplace_back (factoryBase + i, id);
        }
        const auto files = turdpolish::listUserPresetFiles();
        if (! files.empty()) menu.addSectionHeader ("User presets");
        for (int i = 0; i < (int) files.size(); ++i)
        {
            const auto id = turdpolish::userPresetId (files[(size_t) i]);
            menu.addItem (userBase + i, files[(size_t) i].getFileNameWithoutExtension(), true,
                          presetPins[index] == id);
            choices.emplace_back (userBase + i, id);
        }
        juce::WeakReference<TurdPolishTray> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options(), [safe, index, choices] (int choice)
        {
            if (safe == nullptr) return;
            const auto found = std::find_if (choices.begin(), choices.end(), [choice] (const auto& item)
                { return item.first == choice; });
            if (found == choices.end()) return;
            if (safe->presetPins[1 - index] == found->second)
                safe->presetPins[1 - index] = safe->presetPins[index];
            safe->presetPins[index] = found->second;
            safe->persistPresetPins();
            if (safe->onPinnedPresetSlotsChanged)
                safe->onPinnedPresetSlotsChanged (safe->presetPins);
        });
    }

    void showMenu ()
    {
        focusForMenu ();
        juce::PopupMenu menu;
        const auto activePreset = getCurrentPresetName ? getCurrentPresetName() : juce::String ("Unknown");
        menu.addItem (8, "Current preset: " + activePreset, false);
        menu.addSeparator();
        menu.addItem (1, "Show TurdPolish");
        menu.addItem (2, "Virtual microphone setup...");
        menu.addItem (3, "Audio settings...");
        menu.addSubMenu ("App settings", makePreferencesMenu());
        menu.addItem (5, "Rename virtual microphone...");
        menu.addSubMenu ("Keyboard shortcuts", makeShortcutMenu());
        menu.addSeparator();
        menu.addItem (4, "Exit TurdPolish");
        juce::WeakReference<TurdPolishTray> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safe] (int choice)
        {
            if (safe == nullptr) return;
            safe->finishMenu ();
            if (choice == 1 && safe->showWindow) safe->showWindow();
            if (choice == 2 && safe->setup) safe->setup();
            if (choice == 3 && safe->audioSettings) safe->audioSettings();
            if (choice == 5 && safe->renameMicrophone) safe->renameMicrophone();
            if (choice == 4 && safe->quit) safe->quit();
            safe->handlePreferenceChoice (choice);
            safe->handleShortcutChoice (choice);
        });
    }

    juce::PopupMenu makePreferencesMenu() const
    {
        juce::PopupMenu menu;
        menu.addItem (6, "Start TurdPolish when I sign in", true, isStartupEnabled());
        menu.addItem (7, "Minimise to tray when I close TurdPolish", true, minimiseOnCloseEnabled());
        return menu;
    }

    bool isStartupEnabled() const
    {
        return juce::WindowsRegistry::valueExists (turdpolish::standalone::startupRegistryValue);
    }

    bool minimiseOnCloseEnabled() const
    {
        return settings == nullptr || settings->getBoolValue ("minimiseOnClose", true);
    }

    void handlePreferenceChoice (int choice)
    {
        if (choice == 6)
        {
            const auto executable = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
            const bool enable = ! isStartupEnabled();
            const bool succeeded = enable
                ? juce::WindowsRegistry::setValue (turdpolish::standalone::startupRegistryValue,
                                                   turdpolish::standalone::startupCommandFor (executable))
                : juce::WindowsRegistry::deleteValue (turdpolish::standalone::startupRegistryValue);
            if (! succeeded)
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                    "Could not update startup setting", "Windows did not allow the sign-in setting to be changed.");
            return;
        }

        if (choice == 7 && settings != nullptr)
        {
            settings->setValue ("minimiseOnClose", ! minimiseOnCloseEnabled());
            if (saveSettings) saveSettings();
        }
    }

    std::array<Shortcut, 3> shortcuts {{
        { "Mute or unmute mic", "hotkeyMute", VK_F9 },
        { "Show TurdPolish", "hotkeyShow", VK_F10 },
        { "Switch Preset", "hotkeySuperstar", VK_F11 }
    }};
    std::array<juce::String, 2> presetPins {{ turdpolish::factoryPresetId (3),
                                              turdpolish::factoryPresetId (4) }};
    juce::PropertySet* settings = nullptr;
    JUCE_DECLARE_WEAK_REFERENCEABLE (TurdPolishTray)
};

// Copies the VB-CABLE recording endpoint to the current Windows playback device.
// This gives the standalone app a local listen path without changing its primary
// output, which remains CABLE Input for Discord and other recording apps.
class CableLocalMonitor final : private juce::AudioIODeviceCallback
{
public:
    bool setUserMonitorEnabled (bool enabled, const juce::String& preferredType,
                                double sampleRate, juce::String& error)
    {
        const bool previous = userMonitorEnabled.load();
        userMonitorEnabled.store (enabled);
        if (updateDevice (preferredType, sampleRate, error)) return true;
        userMonitorEnabled.store (previous);
        juce::String ignored;
        updateDevice (preferredType, sampleRate, ignored);
        return false;
    }

    bool setPrivatePreviewEnabled (bool enabled, const juce::String& preferredType,
                                   double sampleRate, juce::String& error)
    {
        const bool previous = privatePreviewEnabled.load();
        privatePreviewEnabled.store (enabled);
        if (enabled) previewQueue.requestFlush();
        if (updateDevice (preferredType, sampleRate, error)) return true;
        privatePreviewEnabled.store (previous);
        juce::String ignored;
        updateDevice (preferredType, sampleRate, ignored);
        return false;
    }

    void writePrivatePreview (const float* const* channels, int numChannels, int numSamples) noexcept
    {
        if (channels == nullptr || numSamples <= 0) return;
        previewQueue.write (numChannels > 0 ? channels[0] : nullptr,
                            numChannels > 1 ? channels[1] : nullptr,
                            (std::size_t) numSamples);
    }

    void close()
    {
        userMonitorEnabled.store (false);
        privatePreviewEnabled.store (false);
        manager.removeAudioCallback (this);
        manager.closeAudioDevice();
    }

private:
    bool updateDevice (const juce::String& preferredType, double sampleRate, juce::String& error)
    {
        const bool needsCableInput = userMonitorEnabled.load();
        const bool shouldOpen = needsCableInput || privatePreviewEnabled.load();
        auto* current = manager.getCurrentAudioDevice();
        if (shouldOpen && current != nullptr && current->isPlaying()
            && (! current->getActiveInputChannels().isZero()) == needsCableInput)
            return true;
        manager.removeAudioCallback (this);
        manager.closeAudioDevice();
        if (! shouldOpen) return true;

        auto& types = manager.getAvailableDeviceTypes();
        juce::AudioIODeviceType* selectedType = nullptr;
        juce::String inputName, outputName;

        auto findDevices = [&] (juce::AudioIODeviceType& type)
        {
            type.scanForDevices();
            const auto outputs = type.getDeviceNames (false);
            juce::String cableInput;
            if (needsCableInput)
            {
                for (const auto& name : type.getDeviceNames (true))
                    if (turdpolish::routing::isVbCableRecording (name))
                    {
                        cableInput = name;
                        break;
                    }
                if (cableInput.isEmpty()) return false;
            }

            juce::String playback;
            const int defaultIndex = type.getDefaultDeviceIndex (false);
            if (juce::isPositiveAndBelow (defaultIndex, outputs.size())
                && ! outputs[defaultIndex].containsIgnoreCase ("CABLE")
                && ! outputs[defaultIndex].containsIgnoreCase ("VB-Audio"))
                playback = outputs[defaultIndex];
            if (playback.isEmpty())
                for (const auto& candidate : outputs)
                    if (! candidate.containsIgnoreCase ("CABLE")
                        && ! candidate.containsIgnoreCase ("VB-Audio"))
                    {
                        playback = candidate;
                        break;
                    }
            if (playback.isEmpty()) return false;

            selectedType = &type;
            inputName = cableInput;
            outputName = playback;
            return true;
        };

        if (preferredType.isNotEmpty())
            for (auto* type : types)
                if (type->getTypeName() == preferredType && findDevices (*type)) break;
        if (selectedType == nullptr)
            for (auto* type : types)
                if (findDevices (*type)) break;

        if (selectedType == nullptr)
        {
            error = needsCableInput
                ? "Live monitoring needs VB-CABLE's CABLE Output and a Windows playback device."
                : "Private preview needs a Windows playback device. Check your speakers or headphones.";
            return false;
        }

        juce::AudioDeviceManager::AudioDeviceSetup setup;
        setup.inputDeviceName = inputName;
        setup.outputDeviceName = outputName;
        setup.useDefaultInputChannels = needsCableInput;
        setup.useDefaultOutputChannels = true;
        setup.sampleRate = sampleRate;
        juce::XmlElement deviceState ("DEVICESETUP");
        deviceState.setAttribute ("deviceType", selectedType->getTypeName());
        deviceState.setAttribute ("audioInputDeviceName", inputName);
        deviceState.setAttribute ("audioOutputDeviceName", outputName);
        if (! needsCableInput) deviceState.setAttribute ("audioDeviceInChans", "0");
        error = manager.initialise (needsCableInput ? 1 : 0, 2, &deviceState, false, {}, &setup);
        if (error.isNotEmpty())
        {
            manager.closeAudioDevice();
            return false;
        }
        manager.addAudioCallback (this);
        return true;
    }

    void audioDeviceIOCallbackWithContext (const float* const* inputs, int numInputs,
                                           float* const* outputs, int numOutputs, int numSamples,
                                           const juce::AudioIODeviceCallbackContext&) override
    {
        if (outputs == nullptr) return;
        for (int c = 0; c < numOutputs; ++c)
        {
            if (outputs[c] == nullptr) continue;
            const int inputChannel = numInputs == 1 ? 0 : c;
            if (userMonitorEnabled.load (std::memory_order_relaxed) && inputs != nullptr
                && inputChannel < numInputs && inputs[inputChannel] != nullptr)
                juce::FloatVectorOperations::copy (outputs[c], inputs[inputChannel], numSamples);
            else
                juce::FloatVectorOperations::clear (outputs[c], numSamples);
        }

        std::array<float, 256> previewLeft {}, previewRight {};
        for (int offset = 0; offset < numSamples; offset += (int) previewLeft.size())
        {
            const int count = juce::jmin ((int) previewLeft.size(), numSamples - offset);
            const auto read = previewQueue.readFrames (previewLeft.data(), previewRight.data(), (std::size_t) count);
            for (int c = 0; c < numOutputs; ++c)
            {
                if (outputs[c] == nullptr) continue;
                const float* preview = c == 0 ? previewLeft.data() : previewRight.data();
                for (std::size_t i = 0; i < read; ++i)
                    outputs[c][offset + (int) i] += preview[i];
            }
        }
    }

    void audioDeviceAboutToStart (juce::AudioIODevice*) override {}
    void audioDeviceStopped() override {}

    std::atomic<bool> userMonitorEnabled { false };
    std::atomic<bool> privatePreviewEnabled { false };
    turdpolish::SessionPreviewQueue previewQueue;
    juce::AudioDeviceManager manager;
};

class TurdPolishDesktopApp final : public juce::JUCEApplication, private juce::Timer, private juce::ChangeListener
{
public:
    const juce::String getApplicationName() override { return "TurdPolish"; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise (const juce::String& arguments) override
    {
        if (arguments.contains ("--quit")) { quit(); return; }
        smokeTest = arguments.contains ("--smoke-test");
        const bool hadVirtualSetupFlag = virtualSetupFlag().existsAsFile();
        const bool hadCalibrationFlag = calibrationFlag().existsAsFile();
        if (! smokeTest)
            turdpolish::windows_audio::restorePlaybackDefaults (
                juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                    .getSiblingFile ("playback-defaults.xml"), false);
        juce::PropertiesFile::Options options;
        options.applicationName = "TurdPolish";
        options.filenameSuffix = ".settings";
        appProperties.setStorageParameters (options);
        auto* settings = smokeTest ? nullptr : appProperties.getUserSettings();
        const auto savedDevices = settings != nullptr ? settings->getXmlValue ("audioSetup") : nullptr;
        const auto savedOutput = savedDevices != nullptr ? savedDevices->getStringAttribute ("audioOutputDeviceName")
                                                        : juce::String();
        preferredMic = settings != nullptr ? settings->getValue ("virtualRouteMic") : juce::String();
        if (savedDevices != nullptr && turdpolish::routing::isVbCablePlayback (savedOutput))
        {
            const auto savedMic = savedDevices->getStringAttribute ("audioInputDeviceName");
            if (turdpolish::routing::isMicrophoneCandidate (savedMic)) preferredMic = savedMic;
        }
        if (! turdpolish::routing::isMicrophoneCandidate (preferredMic)) preferredMic.clear();
        maintainVirtualRoute = settings != nullptr && turdpolish::routing::shouldMaintainVirtualRoute (
            savedDevices != nullptr, virtualSetupFlag().existsAsFile()
                || settings->getBoolValue ("virtualMicSetupPending", false), savedOutput);
        if (maintainVirtualRoute)
        {
            // JUCE can fall back to speakers while a saved device is starting.
            // Open muted until the intended route has been verified.
            recoveryMuteSaved = true;
            muteBeforeRecovery = savedDevices != nullptr && (settings->containsKey ("virtualRouteRecoveryMute")
                ? settings->getBoolValue ("virtualRouteRecoveryMute") : settings->getBoolValue ("shouldMuteInput", true));
            settings->setValue ("virtualRouteRecoveryMute", muteBeforeRecovery);
            if (preferredMic.isNotEmpty()) settings->setValue ("virtualRouteMic", preferredMic);
            settings->setValue ("shouldMuteInput", true);
        }
        window = std::make_unique<TurdPolishWindow> (settings, [this] { hideWindow(); },
                                                   [this, settings]
                                                   {
                                                       const bool minimiseOnClose = settings == nullptr
                                                           || settings->getBoolValue ("minimiseOnClose", true);
                                                       if (turdpolish::standalone::shouldHideOnClose (
                                                               minimiseOnClose, tray != nullptr && tray->isAvailable()))
                                                           hideWindow();
                                                       else
                                                           systemRequestedQuit();
                                                   },
                                                   [this] { attachProcessorHandlers(); });
        if (maintainVirtualRoute && ! hasPreferredCableRoute())
            attemptAutomaticRoute();
        else if (maintainVirtualRoute)
            finishRouteRecovery();

        localMonitor = std::make_unique<CableLocalMonitor>();
        tray = std::make_unique<TurdPolishTray>();
        tray->showWindow = [this] { showWindow(); };
        tray->setup = [this] { showVirtualSetup(); };
        tray->audioSettings = [this] { showAudioSettings(); };
        tray->renameMicrophone = [this] { renameVirtualMicrophone(); };
        tray->quit = [this] { systemRequestedQuit(); };
        tray->saveSettings = [this] { appProperties.saveIfNeeded(); };
        tray->toggleMute = [this] { toggleLiveMic(); };
        tray->switchPinnedPresets = [this] (juce::String first, juce::String second)
            { switchPinnedPresets (first, second); };
        tray->onPinnedPresetSlotsChanged = [this] (TurdPolishTray::PresetPins pins)
        {
            if (window != nullptr)
                if (auto* p = dynamic_cast<TurdPolishAudioProcessor*> (window->getAudioProcessor()))
                    p->setPinnedPresetSlots (std::move (pins));
        };
        tray->getCurrentPresetName = [this]
        {
            if (window == nullptr || window->getAudioProcessor() == nullptr) return juce::String ("Unknown");
            auto* p = dynamic_cast<TurdPolishAudioProcessor*> (window->getAudioProcessor());
            if (p == nullptr) return juce::String ("Unknown");
            auto name = p->getActivePresetName();
            if (p->isActivePresetModified()) name += juce::String::fromUTF8 (" \xC2\xB7 ") + "Modified";
            return name;
        };
        if (! smokeTest) tray->initialiseShortcuts (settings);
        attachProcessorHandlers();
        if (! smokeTest)
        {
            window->getDeviceManager().addChangeListener (this);
            syncMicProfile();
            refreshAvailableMicrophones();
        }
        if (! smokeTest)
        {
            const auto* turdPolishProc = window != nullptr
                ? dynamic_cast<TurdPolishAudioProcessor*> (window->getAudioProcessor())
                : nullptr;
            const bool hasSavedCal = turdPolishProc != nullptr && turdPolishProc->hasSavedCalibration();
            const bool dismissed = settings != nullptr && settings->getBoolValue ("autoCalibrationDismissed", false);
            const bool rawBackground = arguments.contains ("--background");
            const bool overrideBackground = turdpolish::standalone::shouldOverrideBackgroundForFirstSetup (
                smokeTest, rawBackground, hadVirtualSetupFlag || hadCalibrationFlag, hasSavedCal, dismissed);
            effectiveBackgroundLaunch = rawBackground && ! overrideBackground;
            if (! effectiveBackgroundLaunch)
                autoCalibrationArmed = hadCalibrationFlag || (! hasSavedCal && ! dismissed);
        }

        if ((! effectiveBackgroundLaunch || ! tray->isAvailable()) && ! smokeTest) showWindow();
        checkAutoCalibrationReadiness();
        if ((maintainVirtualRoute || autoCalibrationArmed) && ! smokeTest) startTimer (3000);
        if (smokeTest)
            juce::Timer::callAfterDelay (1500, []
            {
                if (auto* app = juce::JUCEApplicationBase::getInstance()) app->systemRequestedQuit();
            });
    }

    void anotherInstanceStarted (const juce::String& arguments) override
    {
        if (arguments.contains ("--quit")) systemRequestedQuit();
        else showWindow();
    }

    void systemRequestedQuit() override
    {
        if (window != nullptr && ! smokeTest)
        {
            window->pluginHolder->savePluginState();
            window->pluginHolder->saveAudioDeviceState();
        }
        appProperties.saveIfNeeded();
        quit();
    }

    void shutdown() override
    {
        stopTimer();
        if (window != nullptr)
        {
            window->getDeviceManager().removeChangeListener (this);
            if (autoProfilesEnabled()) saveMicProfile (activeProfileMic);
        }
        if (processor != nullptr)
        {
            processor->setLocalMonitorHandler ({});
            processor->setShortcutMenuHandler ({});
            processor->setSignalCheckHandler ({});
            processor->setMicStatusHandlers ({}, {});
            processor->setChooseMicHandler ({});
        }
        if (localMonitor != nullptr)
            localMonitor->close();
        if (window != nullptr && ! smokeTest)
        {
            window->pluginHolder->savePluginState();
            window->pluginHolder->saveAudioDeviceState();
        }
        tray.reset();
        window.reset();
        appProperties.saveIfNeeded();
    }

private:
    enum class MicSetup { ready, missingCable, noMic, chooseMic, retry };

    void attachProcessorHandlers()
    {
        processor = dynamic_cast<StandaloneMonitorControl*> (window->getAudioProcessor());
        if (processor == nullptr) return;

        if (auto* p = dynamic_cast<TurdPolishAudioProcessor*> (processor))
        {
            if (tray != nullptr) p->setPinnedPresetSlots (tray->getPresetPins());
            p->pinnedPresetSlotsChanged = [this] (TurdPolishAudioProcessor::PinnedPresetSlots pins)
            {
                if (tray != nullptr) tray->setPresetPinsFromEditor (std::move (pins));
            };
        }

        processor->setShortcutMenuHandler ([this] (juce::Component& anchor) { tray->showShortcutMenu (anchor); });
        processor->setSignalCheckHandler ([this] (juce::Component& anchor) { showSignalCheck (anchor); });
        processor->setMicStatusHandlers ([this] { return readMicStatus(); },
                                         [this] (juce::Component& anchor) { recoverMic (anchor); });
        processor->setChooseMicHandler ([this] (juce::Component& anchor) { showMicrophoneSwitchMenu (anchor); });
        processor->setLocalMonitorHandler ([this] (bool enabled)
        {
            juce::String error;
            const auto type = window->getDeviceManager().getCurrentAudioDeviceType();
            auto* device = window->getDeviceManager().getCurrentAudioDevice();
            const auto sampleRate = device != nullptr ? device->getCurrentSampleRate() : 0.0;
            if (! localMonitor->setUserMonitorEnabled (enabled, type, sampleRate, error))
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                    "Local monitor", error);
                return false;
            }

            if (auto* settings = window->pluginHolder->settings.get())
            {
                settings->setValue ("localMonitorEnabled", enabled);
                appProperties.saveIfNeeded();
            }
            return true;
        });
        processor->setSessionPreviewHandler ([this] (bool enabled)
        {
            juce::String error;
            const auto type = window->getDeviceManager().getCurrentAudioDeviceType();
            auto* device = window->getDeviceManager().getCurrentAudioDevice();
            const auto sampleRate = device != nullptr ? device->getCurrentSampleRate() : 0.0;
            if (! localMonitor->setPrivatePreviewEnabled (enabled, type, sampleRate, error))
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                    "Private preview", error);
                return false;
            }
            return true;
        });
        processor->setSessionPreviewBlockHandler ([this] (const float* const* channels, int numChannels,
                                                           int numSamples)
        {
            localMonitor->writePrivatePreview (channels, numChannels, numSamples);
        });

        if (auto* settings = window->pluginHolder->settings.get();
            settings != nullptr && settings->getBoolValue ("localMonitorEnabled", false)
            && ! processor->setLocalMonitorEnabled (true))
        {
            settings->setValue ("localMonitorEnabled", false);
            appProperties.saveIfNeeded();
        }
    }

    bool hasWorkingAudio() const
    {
        auto* device = window->getDeviceManager().getCurrentAudioDevice();
        return device != nullptr && device->isPlaying()
            && ! device->getActiveInputChannels().isZero()
            && ! device->getActiveOutputChannels().isZero();
    }

    bool hasWorkingCableRoute() const
    {
        const auto setup = window->getDeviceManager().getAudioDeviceSetup();
        return hasWorkingAudio() && turdpolish::routing::isVbCablePlayback (setup.outputDeviceName)
            && turdpolish::routing::isMicrophoneCandidate (setup.inputDeviceName);
    }

    bool hasPreferredCableRoute() const
    {
        return hasWorkingCableRoute() && (preferredMic.isEmpty()
            || window->getDeviceManager().getAudioDeviceSetup().inputDeviceName == preferredMic);
    }

    bool isAudioInputMuted() const
    {
        return (bool) window->pluginHolder->getMuteInputValue().getValue();
    }

    StandaloneMicStatus readMicStatus() const
    {
        const int micCount = cachedMicrophoneDevices.size();
        switch (micSetup)
        {
            case MicSetup::missingCable: return { "The virtual microphone is missing.", "Get virtual microphone", false, {}, {}, micCount };
            case MicSetup::noMic:        return { "Connect your microphone and try again.", "Reconnect microphone", false, {}, {}, micCount };
            case MicSetup::chooseMic:    return { "Which microphone do you want to use?", "Choose microphone", false, {}, {}, micCount };
            case MicSetup::retry:        return { "TurdPolish couldn't connect to your audio devices.", "Reconnect microphone", false, {}, {}, micCount };
            case MicSetup::ready:        break;
        }

        if (! hasWorkingAudio())
            return { "The microphone or output is disconnected.", "Reconnect microphone", false, {}, {}, micCount };

        juce::String hint;
        if (hasWorkingCableRoute())
        {
            auto* type = window->getDeviceManager().getCurrentDeviceTypeObject();
            if (type != nullptr)
                for (const auto& name : type->getDeviceNames (true))
                    if (turdpolish::routing::isVbCableRecording (name))
                    {
                        hint = "In Discord or a recorder, choose " + name;
                        break;
                    }
        }
        const auto setup = window->getDeviceManager().getAudioDeviceSetup();
        StandaloneMicStatus status { hint, {}, isAudioInputMuted(), setup.inputDeviceName, setup.outputDeviceName, micCount };
        if (auto* device = window->getDeviceManager().getCurrentAudioDevice())
        {
            if (status.inputDevice.isEmpty() && device->getActiveInputChannels().countNumberOfSetBits() > 0)
                status.inputDevice = device->getName();
            if (status.outputDevice.isEmpty() && device->getActiveOutputChannels().countNumberOfSetBits() > 0)
                status.outputDevice = device->getName();
        }
        return status;
    }

    void recoverMic (juce::Component& anchor)
    {
        if (micSetup == MicSetup::ready && hasWorkingAudio())
        {
            if (isAudioInputMuted())
            {
                window->pluginHolder->getMuteInputValue().setValue (false);
                enableLiveMicOutput();
            }
            return;
        }

        if (micSetup == MicSetup::ready)
        {
            auto& manager = window->getDeviceManager();
            const auto previous = manager.getAudioDeviceSetup();
            if (previous.outputDeviceName.isEmpty() && previous.inputDeviceName.isEmpty())
                manager.initialiseWithDefaultDevices (1, 2);
            else
            {
                manager.closeAudioDevice();
                manager.restartLastAudioDevice();
            }
            if (hasWorkingAudio() || ! turdpolish::routing::isVbCablePlayback (previous.outputDeviceName))
                return;
        }

        const bool offerDownload = micSetup == MicSetup::missingCable;
        routeToCable();
        if (micSetup == MicSetup::missingCable && offerDownload)
            juce::URL ("https://vb-audio.com/Cable/").launchInDefaultBrowser();
        if (micSetup == MicSetup::chooseMic)
            chooseMic (anchor);
    }

    void chooseMic (juce::Component& anchor)
    {
        juce::PopupMenu menu;
        const auto choices = microphoneChoices;
        for (int i = 0; i < choices.size(); ++i)
            menu.addItem (i + 1, choices[i]);
        juce::Component::SafePointer<TurdPolishWindow> safe (window.get());
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anchor),
            [this, safe, choices] (int choice)
            {
                if (safe != nullptr && juce::isPositiveAndBelow (choice - 1, choices.size()))
                    routeToCable (choices[choice - 1]);
            });
    }

    SignalCheckSnapshot readSignalCheckStatus() const
    {
        SignalCheckSnapshot result;
        if (window == nullptr) return result;

        auto& manager = window->getDeviceManager();
        const auto setup = manager.getAudioDeviceSetup();
        result.inputDevice = setup.inputDeviceName;
        result.outputDevice = setup.outputDeviceName;
        if (auto* device = manager.getCurrentAudioDevice())
        {
            if (result.inputDevice.isEmpty() && device->getActiveInputChannels().countNumberOfSetBits() > 0)
                result.inputDevice = device->getName();
            if (result.outputDevice.isEmpty() && device->getActiveOutputChannels().countNumberOfSetBits() > 0)
                result.outputDevice = device->getName();
        }
        result.cableRoute = turdpolish::routing::isVbCablePlayback (result.outputDevice);
        result.audioInputMuted = isAudioInputMuted();

        if (auto* turdPolish = dynamic_cast<TurdPolishAudioProcessor*> (window->getAudioProcessor()))
        {
            result.inputDb = turdPolish->getInputLevelDb();
            result.outputDb = turdPolish->getOutputLevelDb();
            if (auto* parameter = turdPolish->getAPVTS().getRawParameterValue (turdpolish::pid::monitorEnabled))
                result.micMuted = parameter->load() < 0.5f;
        }
        return result;
    }

    void showSignalCheck (juce::Component& anchor)
    {
        if (window == nullptr) return;
        juce::DialogWindow::LaunchOptions options;
        options.dialogTitle = "TurdPolish Signal Check";
        options.dialogBackgroundColour = juce::Colour (0xff11171b);
        options.content.set (new SignalCheckPanel (
            [this] { return readSignalCheckStatus(); },
            [this] (juce::Component& button)
            {
                if (! routeToCable() && micSetup == MicSetup::chooseMic)
                    chooseMic (button);
            }), true);
        options.componentToCentreAround = &anchor;
        options.useNativeTitleBar = true;
        options.resizable = false;
        options.launchAsync();
    }

    static juce::File virtualSetupFlag ()
    {
        return juce::File::getSpecialLocation (juce::File::currentExecutableFile)
            .getSiblingFile ("configure-virtual-mic.flag");
    }

    static juce::File calibrationFlag ()
    {
        return juce::File::getSpecialLocation (juce::File::currentExecutableFile)
            .getSiblingFile ("run-calibration.flag");
    }

    void refreshAvailableMicrophones()
    {
        cachedMicrophoneDevices.clear();
        if (window == nullptr) return;
        auto& manager = window->getDeviceManager();
        if (auto* type = manager.getCurrentDeviceTypeObject())
        {
            type->scanForDevices();
            for (const auto& input : type->getDeviceNames (true))
                if (turdpolish::routing::isMicrophoneCandidate (input))
                    cachedMicrophoneDevices.addIfNotAlreadyThere (input);
        }
    }

    void showMicrophoneSwitchMenu (juce::Component& anchor)
    {
        refreshAvailableMicrophones();
        if (cachedMicrophoneDevices.isEmpty())
        {
            recoverMic (anchor);
            return;
        }
        const auto choices = cachedMicrophoneDevices;
        const auto currentInput = window != nullptr
            ? window->getDeviceManager().getAudioDeviceSetup().inputDeviceName
            : juce::String();
        juce::PopupMenu menu;
        for (int i = 0; i < choices.size(); ++i)
            menu.addItem (i + 1, choices[i], true, choices[i] == currentInput);
        juce::Component::SafePointer<TurdPolishWindow> safe (window.get());
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anchor),
            [this, safe, choices] (int choice)
            {
                if (safe == nullptr || ! juce::isPositiveAndBelow (choice - 1, choices.size()))
                    return;
                const auto selected = choices[choice - 1];
                if (maintainVirtualRoute || hasWorkingCableRoute())
                {
                    routeToCable (selected);
                }
                else
                {
                    auto& manager = window->getDeviceManager();
                    auto setup = manager.getAudioDeviceSetup();
                    setup.inputDeviceName = selected;
                    setup.useDefaultInputChannels = true;
                    manager.setAudioDeviceSetup (setup, true);
                    window->pluginHolder->saveAudioDeviceState();
                    appProperties.saveIfNeeded();
                }
                refreshAvailableMicrophones();
                checkAutoCalibrationReadiness();
            });
    }

    void promptMicrophoneForAutoCalibration()
    {
        autoMicPromptShown = true;
        const auto choices = microphoneChoices;
        auto* dialog = new juce::AlertWindow (
            "Choose your microphone",
            "Select which microphone TurdPolish should calibrate and route to your apps:",
            juce::MessageBoxIconType::NoIcon,
            window.get());
        dialog->addComboBox ("mic", choices, "Microphone");
        if (auto* combo = dialog->getComboBoxComponent ("mic"))
            combo->setSelectedItemIndex (0, juce::dontSendNotification);
        dialog->addButton ("Continue", 1, juce::KeyPress (juce::KeyPress::returnKey));
        dialog->addButton ("Skip", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        juce::Component::SafePointer<TurdPolishWindow> safeWindow (window.get());
        juce::Component::SafePointer<juce::AlertWindow> safeDialog (dialog);
        dialog->enterModalState (true, juce::ModalCallbackFunction::create (
            [this, safeWindow, safeDialog, choices] (int result)
            {
                if (safeWindow == nullptr) return;
                if (result == 1 && safeDialog != nullptr)
                {
                    if (auto* combo = safeDialog->getComboBoxComponent ("mic"))
                    {
                        const int idx = combo->getSelectedItemIndex();
                        if (juce::isPositiveAndBelow (idx, choices.size()))
                        {
                            routeToCable (choices[idx]);
                            refreshAvailableMicrophones();
                            checkAutoCalibrationReadiness();
                            return;
                        }
                    }
                }
                autoCalibrationArmed = false;
                calibrationFlag().deleteFile();
                if (auto* settings = appProperties.getUserSettings())
                {
                    settings->setValue ("autoCalibrationDismissed", true);
                    appProperties.saveIfNeeded();
                }
            }), true);
    }

    void checkAutoCalibrationReadiness()
    {
        if (! autoCalibrationArmed || smokeTest || window == nullptr || processor == nullptr)
            return;
        if (micSetup == MicSetup::missingCable)
        {
            autoCalibrationArmed = false;
            return;
        }
        if (micSetup == MicSetup::chooseMic && microphoneChoices.size() > 1
            && window->isVisible() && ! autoMicPromptShown)
        {
            promptMicrophoneForAutoCalibration();
            return;
        }
        if (turdpolish::standalone::shouldAutoStartCalibration (
                smokeTest, effectiveBackgroundLaunch, window->isVisible(),
                autoCalibrationArmed, micSetup == MicSetup::ready,
                hasWorkingAudio(), isAudioInputMuted()))
        {
            autoCalibrationArmed = false;
            calibrationFlag().deleteFile();
            if (auto* settings = appProperties.getUserSettings())
            {
                settings->setValue ("autoCalibrationDismissed", true);
                appProperties.saveIfNeeded();
            }
            processor->requestAutoCalibration();
        }
    }

    juce::AudioProcessorParameterWithID* findLiveMicParameter ()
    {
        if (window == nullptr || window->getAudioProcessor() == nullptr) return nullptr;
        for (auto* parameter : window->getAudioProcessor()->getParameters())
            if (auto* identified = dynamic_cast<juce::AudioProcessorParameterWithID*> (parameter))
                if (identified->paramID == turdpolish::pid::monitorEnabled)
                    return identified;
        return nullptr;
    }

    void enableLiveMicOutput ()
    {
        if (auto* parameter = findLiveMicParameter())
            parameter->setValueNotifyingHost (1.0f);
    }

    void toggleLiveMic ()
    {
        if (auto* parameter = findLiveMicParameter())
        {
            const bool mute = parameter->getValue() > 0.5f && ! isAudioInputMuted();
            if (! mute && hasWorkingAudio() && micSetup == MicSetup::ready)
                window->pluginHolder->getMuteInputValue().setValue (false);
            parameter->setValueNotifyingHost (mute ? 0.0f : 1.0f);
            if (! window->isVisible())
                tray->showInfoBubble ("TurdPolish", mute || isAudioInputMuted() ? "Mic muted"
                    : readMicStatus().action.isNotEmpty() ? "Open TurdPolish to reconnect your mic." : "Mic live");
        }
    }

    void switchPinnedPresets (const juce::String& first, const juce::String& second)
    {
        if (window == nullptr || window->getAudioProcessor() == nullptr) return;
        auto* targetProcessor = dynamic_cast<TurdPolishAudioProcessor*> (window->getAudioProcessor());
        if (targetProcessor == nullptr || ! targetProcessor->supportsStandalone()) return;
        juce::String error;
        if (! targetProcessor->applyNextPinnedPreset (first, second, error))
            tray->showInfoBubble ("TurdPolish", error.isNotEmpty() ? error : "Could not switch presets.");
        else if (! window->isVisible())
            tray->showInfoBubble ("TurdPolish", "Preset switched to " + targetProcessor->getActivePresetName());
    }

    void renameVirtualMicrophone ()
    {
        showWindow ();
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::InfoIcon,
            "Rename virtual microphone",
            "Open the Recording tab, select CABLE Output, then Properties. "
            "Change the name at the top to TurdPolish Microphone and select OK. "
            "Leave CABLE Input on the Playback tab unchanged for automatic routing.",
            "Open Sound settings", "Cancel", window.get(),
            juce::ModalCallbackFunction::create ([] (int result)
            {
                if (result == 1)
                    ShellExecuteW (nullptr, L"open", L"control.exe", L"mmsys.cpl,,1", nullptr, SW_SHOWNORMAL);
            }));
    }

    void showWindow()
    {
        if (window == nullptr) return;
        window->setMinimised (false);
        window->setVisible (true);
        window->toFront (true);
    }

    void hideWindow()
    {
        if (window == nullptr) return;
        if (tray == nullptr || ! tray->isAvailable())
        {
            window->setMinimised (false);
            window->setVisible (true);
            return;
        }
        window->pluginHolder->savePluginState();
        window->pluginHolder->saveAudioDeviceState();
        appProperties.saveIfNeeded();
        window->setVisible (false);
        if (tray != nullptr)
            tray->showInfoBubble ("TurdPolish is running", "Open TurdPolish from the notification area.");
    }

    void showAudioSettings()
    {
        if (window != nullptr)
        {
            // Opening manual settings cancels a pending automatic setup.
            maintainVirtualRoute = false;
            stopTimer();
            recoveryMuteSaved = false;
            if (auto* settings = appProperties.getUserSettings())
                settings->removeValue ("virtualRouteRecoveryMute");
            virtualSetupFlag().deleteFile();
            preferredMic.clear();
            setMicSetup (MicSetup::ready);
            showWindow();
            window->pluginHolder->showAudioSettingsDialog();
        }
    }

    void setMicSetup (MicSetup state)
    {
        micSetup = state;
        if (auto* settings = appProperties.getUserSettings())
            settings->setValue ("virtualMicSetupPending", state != MicSetup::ready);
    }

    void attemptAutomaticRoute()
    {
        if (! recoveryMuteSaved)
        {
            auto* settings = appProperties.getUserSettings();
            muteBeforeRecovery = settings != nullptr && settings->containsKey ("virtualRouteRecoveryMute")
                ? settings->getBoolValue ("virtualRouteRecoveryMute") : isAudioInputMuted();
            recoveryMuteSaved = true;
        }
        if (routeToCable())
            finishRouteRecovery();
        else
        {
            // JUCE may have opened a fallback speaker when the cable was absent.
            // Never send the microphone there while waiting for the cable.
            window->pluginHolder->getMuteInputValue().setValue (true);
            if (auto* settings = appProperties.getUserSettings())
                settings->setValue ("virtualRouteRecoveryMute", muteBeforeRecovery);
            appProperties.saveIfNeeded();
        }
    }

    void finishRouteRecovery()
    {
        window->pluginHolder->getMuteInputValue().setValue (muteBeforeRecovery);
        recoveryMuteSaved = false;
        setMicSetup (MicSetup::ready);
        virtualSetupFlag().deleteFile();
        if (auto* settings = appProperties.getUserSettings())
        {
            settings->removeValue ("virtualRouteRecoveryMute");
            const auto input = window->getDeviceManager().getAudioDeviceSetup().inputDeviceName;
            if (turdpolish::routing::isMicrophoneCandidate (input))
            {
                preferredMic = input;
                settings->setValue ("virtualRouteMic", input);
            }
        }
        window->pluginHolder->saveAudioDeviceState();
        appProperties.saveIfNeeded();
        refreshAvailableMicrophones();
        checkAutoCalibrationReadiness();
    }

    bool autoProfilesEnabled()
    {
        auto* settings = appProperties.getUserSettings();
        return settings != nullptr && settings->getBoolValue ("autoMicProfiles", false);
    }

    juce::String currentProfileMic() const
    {
        if (window == nullptr) return {};
        const auto name = window->getDeviceManager().getAudioDeviceSetup().inputDeviceName;
        return turdpolish::routing::isMicrophoneCandidate (name) ? name : juce::String();
    }

    bool saveMicProfile (const juce::String& mic)
    {
        auto* settings = appProperties.getUserSettings();
        auto* p = window != nullptr ? dynamic_cast<TurdPolishAudioProcessor*> (window->getAudioProcessor()) : nullptr;
        if (settings == nullptr || p == nullptr || mic.isEmpty()) return false;
        auto xml = p->createPresetXml();
        const bool ok = xml != nullptr && turdpolish::MicProfiles (*settings).save (mic, *xml);
        if (ok) appProperties.saveIfNeeded();
        return ok;
    }

    bool loadMicProfile (const juce::String& mic)
    {
        auto* settings = appProperties.getUserSettings();
        auto* p = window != nullptr ? dynamic_cast<TurdPolishAudioProcessor*> (window->getAudioProcessor()) : nullptr;
        if (settings == nullptr || p == nullptr) return false;
        auto xml = turdpolish::MicProfiles (*settings).load (mic);
        if (xml == nullptr) return false;
        const bool legacyProfile = xml->getIntAttribute ("soundVersion", 0) < 1;
        if (legacyProfile)
        {
            // Migrate the stored state before replaceState makes it live. The
            // restore path marks explicit presets current, so post-load edits
            // would briefly activate the old effect chain and sound mode.
            if (auto* savedState = xml->getFirstChildElement())
            {
                for (auto* id : { turdpolish::pid::pitchEnabled, turdpolish::pid::fxEnabled,
                                  turdpolish::pid::reverbEnabled, turdpolish::pid::singingEnabled })
                    if (auto* parameter = savedState->getChildByAttribute ("id", id))
                        parameter->setAttribute ("value", 0.0);
                savedState->setAttribute ("soundVersion", 1);
            }
            xml->setAttribute ("soundVersion", 1);
        }
        auto& state = p->getAPVTS();
        const float monitor = state.getRawParameterValue (turdpolish::pid::monitorEnabled)->load();
        const float before = state.getRawParameterValue (turdpolish::pid::compareDry)->load();
        juce::String error;
        if (! p->restorePresetXml (*xml, error)) return false;
        // Switching devices must never change the user's live mute or A/B selection.
        for (auto pair : { std::pair { turdpolish::pid::monitorEnabled, monitor },
                           std::pair { turdpolish::pid::compareDry, before } })
            if (auto* param = state.getParameter (pair.first))
                param->setValueNotifyingHost (param->convertTo0to1 (pair.second));
        return true;
    }

    void syncMicProfile()
    {
        const auto mic = currentProfileMic();
        if (mic.isEmpty() || mic == activeProfileMic) return;
        if (autoProfilesEnabled())
        {
            if (activeProfileMic.isNotEmpty()) saveMicProfile (activeProfileMic);
            loadMicProfile (mic);
        }
        activeProfileMic = mic;
    }

    void changeListenerCallback (juce::ChangeBroadcaster*) override
    {
        refreshAvailableMicrophones();
        syncMicProfile();
        checkAutoCalibrationReadiness();
        if ((! maintainVirtualRoute && ! autoCalibrationArmed) || window == nullptr || micSetup == MicSetup::chooseMic)
            return;

        // A later device change can invalidate a route after the startup repair timer
        // has stopped. Recheck only while TurdPolish still owns the virtual-mic route.
        defaultRepairUntil = 0.0;
        nextRouteAttempt = 0.0;
        startTimer (3000);
    }

    void timerCallback() override
    {
        if (autoCalibrationArmed) checkAutoCalibrationReadiness();
        if ((! maintainVirtualRoute && ! autoCalibrationArmed) || window == nullptr) { stopTimer(); return; }
        if (! maintainVirtualRoute) return;
        const auto now = juce::Time::getMillisecondCounterHiRes();
        if (! hasPreferredCableRoute())
        {
            defaultRepairUntil = 0.0;
            if (micSetup == MicSetup::chooseMic) { if (! autoCalibrationArmed) stopTimer(); return; }
            if (now >= nextRouteAttempt)
            {
                attemptAutomaticRoute();
                nextRouteAttempt = now + 9000.0;
            }
            return;
        }

        auto* settings = appProperties.getUserSettings();
        if (settings == nullptr || ! settings->getBoolValue ("restoreWindowsDefaultMic", true))
        {
            if (! autoCalibrationArmed) stopTimer();
            return;
        }
        // Windows can change its default again while the audio service finishes
        // starting. Check for a short startup window, then leave user choices alone.
        if (defaultRepairUntil == 0.0) defaultRepairUntil = now + 60000.0;
        if (now >= defaultRepairUntil)
        {
            if (! autoCalibrationArmed) stopTimer();
            if (lastDefaultResult != turdpolish::windows_audio::DefaultMicResult::alreadyDefault
                && lastDefaultResult != turdpolish::windows_audio::DefaultMicResult::restored && tray != nullptr)
                tray->showInfoBubble ("TurdPolish", "Windows couldn't select the virtual mic. Choose CABLE Output in Sound settings.");
            return;
        }
        lastDefaultResult = turdpolish::windows_audio::restoreVbCableDefaultMic();
    }

    bool routeToCable (const juce::String& requestedMic = {})
    {
        auto& manager = window->getDeviceManager();
        const auto previous = manager.getAudioDeviceSetup();
        const auto previousType = manager.getCurrentAudioDeviceType();
        const auto currentMic = requestedMic.isNotEmpty() ? requestedMic
            : preferredMic.isNotEmpty() ? preferredMic : previous.inputDeviceName;
        microphoneChoices.clear();
        auto failure = MicSetup::missingCable;
        juce::Array<juce::AudioIODeviceType*> types;
        if (auto* current = manager.getCurrentDeviceTypeObject())
            types.add (current);
        for (auto* type : manager.getAvailableDeviceTypes())
            types.addIfNotAlreadyThere (type);

        for (auto* type : types)
        {
            type->scanForDevices();
            const auto outputs = type->getDeviceNames (false);
            const auto found = std::find_if (outputs.begin(), outputs.end(), turdpolish::routing::isVbCablePlayback);
            if (found == outputs.end()) continue;

            const auto inputs = type->getDeviceNames (true);
            for (const auto& input : inputs)
                if (turdpolish::routing::isMicrophoneCandidate (input))
                    microphoneChoices.addIfNotAlreadyThere (input);

            // A saved physical microphone may appear after the cable. Keep
            // waiting for it instead of silently selecting a different mic.
            if (requestedMic.isEmpty() && ! turdpolish::routing::hasSavedMicrophone (preferredMic, inputs))
            {
                failure = MicSetup::noMic;
                continue;
            }

            const auto input = turdpolish::routing::chooseMicrophone (currentMic, inputs);
            if (input.isEmpty() || (requestedMic.isNotEmpty() && input != requestedMic))
            {
                failure = microphoneChoices.isEmpty() ? MicSetup::noMic : MicSetup::chooseMic;
                // Ask before switching to another driver with a different default microphone.
                if (failure == MicSetup::chooseMic && requestedMic.isEmpty()) break;
                continue;
            }

            auto& mute = window->pluginHolder->getMuteInputValue();
            const bool wasMuted = isAudioInputMuted();
            mute.setValue (true);
            if (type->getTypeName() != previousType)
                manager.setCurrentAudioDeviceType (type->getTypeName(), false);
            auto setup = manager.getAudioDeviceSetup();
            setup.inputDeviceName = input;
            setup.useDefaultInputChannels = true;
            setup.outputDeviceName = *found;
            setup.useDefaultOutputChannels = true;
            if (setup.inputDeviceName != previous.inputDeviceName || setup.outputDeviceName != previous.outputDeviceName)
            {
                setup.sampleRate = 0.0;
                setup.bufferSize = 0;
            }

            if (manager.setAudioDeviceSetup (setup, true).isEmpty() && hasWorkingCableRoute())
            {
                preferredMic = input;
                maintainVirtualRoute = true;
                mute.setValue (false);
                setMicSetup (MicSetup::ready);
                if (auto* settings = appProperties.getUserSettings())
                {
                    settings->setValue ("virtualRouteMic", input);
                    settings->removeValue ("virtualRouteRecoveryMute");
                }
                virtualSetupFlag().deleteFile();
                window->pluginHolder->saveAudioDeviceState();
                appProperties.saveIfNeeded();
                defaultRepairUntil = 0.0;
                refreshAvailableMicrophones();
                checkAutoCalibrationReadiness();
                if (! smokeTest) startTimer (3000);
                return true;
            }

            if (manager.getCurrentAudioDeviceType() != previousType && previousType.isNotEmpty())
                manager.setCurrentAudioDeviceType (previousType, false);
            manager.setAudioDeviceSetup (previous, true);
            mute.setValue (wasMuted);
            failure = MicSetup::retry;
            break;
        }

        setMicSetup (failure);
        appProperties.saveIfNeeded();
        return false;
    }

    void showVirtualSetup()
    {
        juce::PopupMenu menu;
        menu.addItem (1, "Route to installed VB-CABLE");
        menu.addItem (2, "Open VB-CABLE website");
        menu.addItem (3, "Choose audio devices manually...");
        const auto* settings = appProperties.getUserSettings();
        const bool restoreDefault = settings != nullptr && settings->getBoolValue ("restoreWindowsDefaultMic", true);
        menu.addSeparator();
        menu.addItem (4, "Use VB-CABLE as Windows default microphone", true, restoreDefault);
        juce::PopupMenu profiles;
        const auto mic = currentProfileMic();
        profiles.addItem (5, "Save current microphone profile", mic.isNotEmpty());
        profiles.addItem (6, "Load current microphone profile", mic.isNotEmpty());
        profiles.addItem (7, "Auto restore on microphone change", true, autoProfilesEnabled());
        profiles.addItem (8, "Remove current microphone profile", mic.isNotEmpty());
        menu.addSubMenu ("Microphone profiles", profiles);
        menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [this, restoreDefault] (int choice)
        {
            if (choice == 1)
            {
                showWindow();
                if (! routeToCable() && micSetup == MicSetup::chooseMic)
                    chooseMic (*window);
            }
            if (choice == 2) juce::URL ("https://vb-audio.com/Cable/").launchInDefaultBrowser();
            if (choice == 3) showAudioSettings();
            if (choice == 5 || choice == 6)
            {
                const bool ok = choice == 5 ? saveMicProfile (currentProfileMic()) : loadMicProfile (currentProfileMic());
                if (tray != nullptr) tray->showInfoBubble ("TurdPolish", ok
                    ? (choice == 5 ? "Microphone profile saved." : "Microphone profile loaded.")
                    : "No microphone profile could be saved or loaded.");
            }
            if (choice == 7)
            {
                if (auto* userSettings = appProperties.getUserSettings())
                    userSettings->setValue ("autoMicProfiles", ! autoProfilesEnabled());
                activeProfileMic = currentProfileMic();
                appProperties.saveIfNeeded();
            }
            if (choice == 8)
            {
                if (auto* userSettings = appProperties.getUserSettings())
                    turdpolish::MicProfiles (*userSettings).remove (currentProfileMic());
                appProperties.saveIfNeeded();
            }
            if (choice == 4)
            {
                if (auto* userSettings = appProperties.getUserSettings())
                    userSettings->setValue ("restoreWindowsDefaultMic", ! restoreDefault);
                appProperties.saveIfNeeded();
                if (! restoreDefault && (maintainVirtualRoute || hasWorkingCableRoute()))
                {
                    maintainVirtualRoute = true;
                    defaultRepairUntil = 0.0;
                    lastDefaultResult = turdpolish::windows_audio::DefaultMicResult::unavailable;
                    startTimer (3000);
                }
                else if (hasWorkingCableRoute())
                    stopTimer();
            }
        });
    }

    juce::ApplicationProperties appProperties;
    bool smokeTest = false;
    bool effectiveBackgroundLaunch = false;
    bool autoCalibrationArmed = false;
    bool autoMicPromptShown = false;
    bool maintainVirtualRoute = false, recoveryMuteSaved = false, muteBeforeRecovery = false;
    double defaultRepairUntil = 0.0, nextRouteAttempt = 0.0;
    turdpolish::windows_audio::DefaultMicResult lastDefaultResult = turdpolish::windows_audio::DefaultMicResult::unavailable;
    MicSetup micSetup = MicSetup::ready;
    juce::String preferredMic, activeProfileMic;
    juce::StringArray microphoneChoices;
    juce::StringArray cachedMicrophoneDevices;
    StandaloneMonitorControl* processor = nullptr;
    std::unique_ptr<CableLocalMonitor> localMonitor;
    std::unique_ptr<TurdPolishWindow> window;
    std::unique_ptr<TurdPolishTray> tray;
};
}

START_JUCE_APPLICATION (TurdPolishDesktopApp)
