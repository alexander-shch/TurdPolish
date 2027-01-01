#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <vector>

namespace mfui
{
juce::String calibrationCompletionFeedback (const turdpolish::CalibrationResult& result);

inline constexpr float kControlTextFloorPx = 13.0f;
inline constexpr float kMetadataTextFloorPx = 11.0f;

inline float uiDeviceScaleFor (const juce::Component& component) noexcept
{
    return juce::Component::getApproximateScaleFactorForComponent (&component)
         * juce::Desktop::getInstance().getGlobalScaleFactor();
}

inline float uiFontDevicePixels (float logicalHeight, float deviceScale) noexcept
{
    return logicalHeight * juce::jmax (1.0f, deviceScale);
}

enum class MeterZone { neutral, green, amber, red };

inline MeterZone dbfsMeterZone (float db) noexcept
{
    if (! std::isfinite (db) || db < -36.0f) return MeterZone::neutral;
    if (db <= -12.0f) return MeterZone::green;
    if (db <= -3.0f) return MeterZone::amber;
    return MeterZone::red;
}

inline MeterZone truePeakMeterZone (float dbtp) noexcept
{
    if (! std::isfinite (dbtp)) return MeterZone::neutral;
    if (dbtp < -1.0f) return MeterZone::green;
    if (dbtp <= 0.0f) return MeterZone::amber;
    return MeterZone::red;
}

inline MeterZone gainReductionMeterZone (float db) noexcept
{
    if (! std::isfinite (db) || db < 0.0f) return MeterZone::neutral;
    if (db < 6.0f) return MeterZone::green;
    if (db <= 12.0f) return MeterZone::amber;
    return MeterZone::red;
}

inline juce::Colour meterZoneColour (MeterZone zone) noexcept
{
    switch (zone)
    {
        case MeterZone::green: return juce::Colour (0xFF4E9F72);
        case MeterZone::amber: return juce::Colour (0xFFF2992E);
        case MeterZone::red: return juce::Colour (0xFFD95B5B);
        case MeterZone::neutral: return juce::Colour (0xFF636B7A);
    }
    return juce::Colour (0xFF636B7A);
}

inline const juce::Colour kBg          (0xFF111317);
inline const juce::Colour kCard        (0xFF181B21);
inline const juce::Colour kCardBorder  (0xFF2C323E);
inline const juce::Colour kHover       (0xFF262B35);
inline const juce::Colour kInset       (0xFF111317);
inline const juce::Colour kInsetBorder (0xFF2C323E);
inline const juce::Colour kTrack       (0xFF2C323E);
inline const juce::Colour kControl     (0xFF1F232B);
inline const juce::Colour kText        (0xFFE6E8EC);
inline const juce::Colour kTextSoft    (0xFF9AA2B1);
inline const juce::Colour kTextDim     (0xFF636B7A);
inline const juce::Colour kTextMuted   (0xFF636B7A);
inline const juce::Colour kAccent      (0xFFF2992E);
inline const juce::Colour kAccentLight (0xFFFFA83E);
inline const juce::Colour kAccentDeep  (0xFFD9821E);
inline const juce::Colour kAccentFill  (0x23F2992E);
inline const juce::Colour kAmber       (0xFFF2992E);
inline const juce::Colour kAmberBg     (0x23F2992E);
inline const juce::Colour kAmberBorder (0xFF5C4326);
inline const juce::Colour kSignalBlue  (0xFF6B8BA4);
inline const juce::Colour kStatusOk    (0xFF4E9F72);
inline const juce::Colour kStatusWarn  (0xFFD95B5B);
inline const juce::Colour kDark        (0xFF111317);
inline constexpr float kCardRadius = 10.0f;

inline juce::Font makeStyledFont (const char* family, float height, const char* style, float kerning = 0.0f)
{
    juce::FontOptions opts (height);
    opts = opts.withName (family).withStyle (style);
    if (kerning != 0.0f) opts = opts.withKerningFactor (kerning);
    return juce::Font (opts);
}

inline juce::Font makeFont (const char* family, float height, bool bold, float kerning = 0.0f)
{
    juce::FontOptions opts (height);
    opts = opts.withName (family);
    if (bold) opts = opts.withStyle ("Bold");
    if (kerning != 0.0f) opts = opts.withKerningFactor (kerning);
    return juce::Font (opts);
}

inline juce::Font uiSemiBold (float h, float kerning = 0.0f)
{
    return makeStyledFont ("Segoe UI", h > 14.0f ? h * 1.12f : std::max (kControlTextFloorPx, h),
                           "Semibold", kerning);
}

inline juce::Font sectionFont()
{
    return makeStyledFont ("Segoe UI", 13.0f, "Semibold", 0.04f);
}

inline juce::Font groupFont()
{
    return makeStyledFont ("Segoe UI", 13.0f, "Bold", 0.08f);
}

inline juce::Font uiFont (float h, bool bold = false, float kerning = 0.0f)
{
    return makeFont ("Segoe UI", h <= 14.0f
        ? std::max (kControlTextFloorPx, h) : h * 1.08f, bold, kerning);
}

inline juce::Font capsFont (float h)
{
    return makeFont ("Segoe UI", std::max (kMetadataTextFloorPx, h * 1.30f), true, 0.04f);
}

inline juce::Font numFont (float h, bool bold = true)
{
    return makeFont ("Consolas", h <= 14.0f
        ? std::max (kControlTextFloorPx, h) : h * 1.08f, bold, 0.0f);
}
} // namespace mfui

//==============================================================================
// Value box drawn under each rotary (serves as the Slider's text box so typing works).
class KnobValueLabel : public juce::Label
{
public:
    KnobValueLabel();
    void paint (juce::Graphics& g) override;
};

class ConsoleLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ConsoleLookAndFeel();

    juce::Rectangle<int> getTooltipBounds (const juce::String& text, juce::Point<int> mousePosition,
                                           juce::Rectangle<int> parentArea) override;

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider& slider) override;

    void drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           juce::Slider::SliderStyle style, juce::Slider& slider) override;

    juce::Label* createSliderTextBox (juce::Slider& slider) override;

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    void drawComboBox (juce::Graphics& g, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH,
                       juce::ComboBox& box) override;

    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    void drawPopupMenuBackground (juce::Graphics&, int width, int height) override;
    void drawPopupMenuItem (juce::Graphics&, const juce::Rectangle<int>& area,
                            bool isSeparator, bool isActive, bool isHighlighted, bool isTicked,
                            bool hasSubMenu, const juce::String& text, const juce::String& shortcutKeyText,
                            const juce::Drawable* icon, const juce::Colour* textColour) override;
    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                    int& idealWidth, int& idealHeight) override;
};

//==============================================================================
class ConsoleButton : public juce::TextButton
{
public:
    ConsoleButton() : juce::TextButton() {}
    explicit ConsoleButton (const juce::String& text);

    juce::Colour fill { mfui::kCard };
    juce::Colour onFill { mfui::kAccent };
    juce::Colour border { 0 };
    juce::Colour textColour { mfui::kText };
    juce::Colour onTextColour { mfui::kDark };
    float radius = 8.0f;
    float fontSize = 13.0f;
    bool bold = true;
    float kerning = 0.01f;
    float textRightInset = 0.0f;

    enum class Glyph { none, record, play, stop, speaker, close, calibrate, signal, dropdown,
                       liveMuted, slotOne, slotTwo, keyboard, info, reset, save, liveBypass,
                       loop, folder, download, plus };
    Glyph glyph = Glyph::none;

    void paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted,
                      bool shouldDrawButtonAsDown) override;
    void mouseDown (const juce::MouseEvent& event) override;
    void mouseUp (const juce::MouseEvent& event) override;
    void focusGained (FocusChangeType cause) override;
    void focusLost (FocusChangeType cause) override;
    bool keyPressed (const juce::KeyPress& key) override;
    bool shouldDrawKeyboardFocusRing() const noexcept { return keyboardFocusRing; }

private:
    bool keyboardFocusRing = false;
};

class RouteStatusLabel final : public juce::Label
{
public:
    void paint (juce::Graphics& g) override;
};

class ConsoleSlider : public juce::Slider
{
public:
    void paint (juce::Graphics& g) override;
};

class CardComponent : public juce::Component
{
public:
    void paint (juce::Graphics& g) override;
};

class DisclosureButton : public juce::TextButton
{
public:
    DisclosureButton (const juce::String& title, const juce::String& summary);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    void setCollapsedSummary (juce::String summary);

private:
    juce::String collapsedSummary;
};

class PresetStatusCard : public CardComponent, public juce::SettableTooltipClient
{
public:
    void setStatus (juce::String name, juce::String effects);
    void paint (juce::Graphics&) override;
    juce::String getPresetNameForTesting() const { return presetName; }
    juce::String getActiveEffectsForTesting() const { return activeEffects; }

private:
    juce::String presetName { "Custom" };
    juce::String activeEffects { "No effects active" };
};

//==============================================================================
/** Overlay state for the guided calibration captures shown in the Input Analyzer. */
struct GuidedPrompt
{
    enum Stage { off = 0, noise, speech, loud, loudChoice, analyzing };
    Stage stage = off;
    float progress = 0.0f;
    int seconds = 0;
    juce::String step;     // e.g. "STEP 1 OF 3 · ROOM NOISE"
    juce::String message;  // prompt / script / instructions
};

class WaveformView : public juce::Component
{
public:
    explicit WaveformView (TurdPolishAudioProcessor& p) : proc (p) {}

    void setResult (std::shared_ptr<const turdpolish::CalibrationResult> r);
    void setGuided (const GuidedPrompt& p);
    void setFailureText (const juce::String& text);
    void showReference (bool show) { referenceVisible = show; hoveredCurve = -1; repaint(); }
    void showDynamics (bool show) { dynamicsVisible = show; repaint(); }
    void showActivity (bool show) { activityVisible = show; repaint(); }
    void setActiveModule (int module) { activeModule = module; repaint(); }
    bool isActivityVisible() const noexcept { return activityVisible; }
    bool isDynamicsVisible() const noexcept { return dynamicsVisible && ! referenceVisible; }
    void setCompareBefore (bool before) { compareBefore = before; repaint(); }
    void paint (juce::Graphics& g) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    TurdPolishAudioProcessor& proc;
    std::shared_ptr<const turdpolish::CalibrationResult> result;
    juce::String failureText;
    GuidedPrompt guided;
    bool referenceVisible = false;
    bool dynamicsVisible = true, compareBefore = false, activityVisible = false;
    int activeModule = 0;
    int hoveredCurve = -1;
};

class AnalyzerCard : public CardComponent
{
public:
    explicit AnalyzerCard (TurdPolishAudioProcessor& proc);

    void resized() override;
    void paint (juce::Graphics& g) override;

    /** Guided calibration action codes passed to onGuidedAction. */
    enum GuidedAction { retakeNoise = 0, retakeSpeech = 1, captureLoud = 2, skipLoud = 3 };
    std::function<void (int)> onGuidedAction;
    std::function<void()> onClearReferenceMatch;

    void setResult (std::shared_ptr<const turdpolish::CalibrationResult> r);
    void setFailureText (const juce::String& text);
    void setGuided (const GuidedPrompt& p);
    void setActiveModule (int module) { wave.setActiveModule (module); }
    void setLoudButtonLabels (const juce::String& captureLabel, const juce::String& analyzeLabel);
    void setCompareBefore (bool before);
    bool isBefore() const noexcept { return beforeMode; }
    void tickLive();
    void refreshReference() { if (curveButton.getToggleState()) wave.repaint(); }

private:
    void setCompare (bool before);

    TurdPolishAudioProcessor& proc;
    WaveformView wave;
    void chooseProfile (bool save);
    ConsoleButton beforeBtn, afterBtn, curveButton, profileButton, activityButton;
    ConsoleButton retakeNoiseButton, retakeSpeechButton, loudButton, skipLoudButton;
    juce::ToggleButton dynamicsButton;
    ConsoleSlider amountSlider;
    std::unique_ptr<juce::FileChooser> profileChooser;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> amountAttach;
    juce::ToggleButton matchButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> matchAttach;
    std::shared_ptr<const turdpolish::CalibrationResult> result;
    juce::String failureText;
    GuidedPrompt guided;
    bool beforeMode = false;
};

class SessionBar : public CardComponent
{
public:
    enum class QuickTestState { ready, starting, recording, processing };
    static constexpr int metricCardHeight = 46;

    explicit SessionBar (TurdPolishAudioProcessor& proc);

    void resized() override;
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void refresh();
    void setLoadEnabled (bool enabled) { loadButton.setEnabled (enabled); }
    void setQuickTestState (QuickTestState state);
    void setQuickTestEnabled (bool enabled) { quickTestEnabled = enabled; refresh(); }
    void setStatus (juce::String text, bool isError = false, double durationMs = 7000.0);
    void attachHeaderControls (juce::Component& parent);
    juce::ToggleButton& getHeaderMonitorControl();
    ConsoleButton& getHeaderBypassControl() noexcept { return liveBypassButton; }
    juce::Rectangle<int> metricCardBounds (int index) const;
    juce::Rectangle<int> metricLabelBounds (int index) const;
    juce::Rectangle<int> metricValueBounds (int index) const;
    void markCalibrationSession();
    std::function<void()> onLoadWav;
    std::function<void()> onQuickTest;
    std::function<void()> onReferenceSummaryClick;

private:
    juce::Rectangle<int> waveBounds() const;
    void updateButtons (bool playing, bool hasSession);

    TurdPolishAudioProcessor& proc;
    ConsoleButton playButton, loopButton, saveButton, loadButton, liveBypassButton, quickTestButton, referenceSummaryButton;
    ConsoleButton beforeButton, afterButton;
    juce::ToggleButton liveMonitorButton, localMonitorButton, levelMatchButton, referenceBypassButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> matchAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> referenceBypassAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> monitorAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> liveBypassAttach;

    bool lastPlaying = false;
    bool lastHasSession = false;
    bool lastLoop = false;
    bool lastBefore = false;
    bool lastMonitor = true;
    bool lastSaving = false;
    bool privatePreviewActive = false;
    bool quickTestEnabled = true;
    bool headerControlsAttached = false;
    bool calibrationSession = false;
    unsigned long long calibrationSessionSourceGeneration = 0;
    QuickTestState quickTestState = QuickTestState::ready;
    double privatePreviewStopAtMs = 0.0;
    juce::String statusText;
    bool statusIsError = false;
    double statusUntilMs = 0.0;

    // cached session waveform (the buffer can be up to 60 s; don't rescan it at 30 fps)
    std::vector<float> cachedWave;
    int cachedWaveGen = -1;
    int cachedWaveBars = 0;
    bool cachedWaveBefore = false;
};

class MeterCard : public CardComponent, public juce::SettableTooltipClient
{
public:
    using ScopeLabelBounds = std::array<juce::Rectangle<float>, 4>;

    explicit MeterCard (TurdPolishAudioProcessor& processor);
    void setState (float inDb, float outDb, float grDb, float lufs, float tp);
    void setInputGuidance (bool noLiveInput, bool standalone);
    void setActiveModule (int module);
    static ScopeLabelBounds scopeLabelBoundsForAudit (int width, int height,
        float gateThresholdDb, float compThresholdDb, bool gateEnabled,
        bool compEnabled, bool deesserLabelVisible, float deesserFrequencyHz,
        bool liveSignalAvailable, bool sessionAudition = false);
    std::function<void()> onReset;
    void mouseDown (const juce::MouseEvent&) override { if (onReset) onReset(); }
    void paint (juce::Graphics& g) override;

private:
    TurdPolishAudioProcessor& proc;
    int activeModule = 0;
    float inDb = -120.0f, outDb = -120.0f, grDb = 0.0f, lufs = -120.0f, truePeak = -120.0f;
};

class ChainCard : public CardComponent, public juce::SettableTooltipClient
{
public:
    explicit ChainCard (TurdPolishAudioProcessor& proc, bool effectsOnly = false);

    std::function<void (int)> onSelect;
    void setSelected (int index);
    int getSelected() const noexcept { return selected; }
    void refreshEnabledStates();
    void removeEffect (int module);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    bool keyPressed (const juce::KeyPress& key) override;

    juce::Rectangle<int> rowBounds (int module) const;
    int getContentHeight() const noexcept;
    void scrollSelectionIntoView();
    void openOrderMenu() { showAddMenu(); }

private:
    TurdPolishAudioProcessor& proc;
    bool effectsOnly = false;
    int selected = 0;
    int dragModule = -1;
    int dragOriginY = 0;
    std::array<bool, turdpolish::moduleCount> enabledCache {};
    turdpolish::ModuleOrder orderCache = turdpolish::defaultModuleOrder;
    void showAddMenu();
    void moveModule (int module, int direction);
    void setParameter (const char* id, float value);
    int rowHeight() const;
    bool groupVisible (int group) const;
};

class ChainStripViewport : public juce::Viewport
{
public:
    explicit ChainStripViewport (const juce::String& name) : juce::Viewport (name) {}
    void paintOverChildren (juce::Graphics& g) override;
};

class SignalChainBar : public CardComponent, public juce::SettableTooltipClient, private juce::Timer
{
public:
    static constexpr int leadingGapPx = 22;
    static constexpr int connectorGapPx = 26;
    static constexpr int trailingPadPx = 12;
    static constexpr float plusDiameterPx = 16.0f;

    explicit SignalChainBar (TurdPolishAudioProcessor& proc);

    std::function<void (int)> onSelect;
    void setSelected (int module);
    void refreshEnabledStates();
    bool hasUninsertedModules() const noexcept;
    int getContentHeight() const noexcept { return 46; }
    int getContentWidth() const;
    void scrollSelectionIntoView();
    void openOrderMenu (juce::Component* anchor = nullptr);
    void openAddMenu (juce::Component* anchor = nullptr);
    void insertModuleInRecommendedSlot (int module);
    void resetOrder();

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void timerCallback() override;

    juce::Rectangle<int> rowBounds (int module) const;
    juce::Rectangle<int> statusIndicatorBounds (int module) const;
    juce::Rectangle<int> dragHandleBounds (int module) const;
    juce::Rectangle<int> pinIndicatorBounds (int module) const;
    juce::Rectangle<float> plusIndicatorBounds (int gap) const;
    int dropIndicatorGap() const noexcept { return dropGap; }
    int hoveredGapIndex() const noexcept { return hoveredGap >= 0 ? hoveredGap : activeMenuGap; }
    bool isDraggingModule() const noexcept { return dragging; }
    int selectedModule() const noexcept { return selected; }

private:
    TurdPolishAudioProcessor& proc;
    int selected = (int) turdpolish::Module::gate;
    int hoveredModule = -1;
    int hoveredGap = -1;
    int pendingHoveredGap = -1;
    int activeMenuGap = -1;
    int dragModule = -1;
    int pressedStatusModule = -1;
    int dropGap = -1;
    bool dragging = false;
    std::array<bool, turdpolish::moduleCount> enabledCache {};
    std::array<bool, turdpolish::moduleCount> insertedCache {};
    turdpolish::ModuleOrder orderCache = turdpolish::defaultModuleOrder;

    int tabWidth (int module) const;
    std::vector<int> visibleModules (int excluding = -1) const;
    int gapAtX (int x) const;
    int gapCentreX (int gap) const;
    void setParameter (const char* id, float value);
    void writeOrder (const turdpolish::ModuleOrder& order);
    void moveModule (int module, int direction);
    void moveModuleToGap (int module, int gap);
    void insertModule (int module, int gap);
    void removeModule (int module);
    juce::PopupMenu buildAddMenu (bool& hasAnyItems) const;
    void showAddMenu (int gap);
};

class ChainOverview : public CardComponent
{
public:
    explicit ChainOverview (TurdPolishAudioProcessor&);
    void refresh();
    void resized() override;
    void paint (juce::Graphics&) override;
    std::function<void (int)> onSelect;
    static constexpr int preferredHeight = 132;

private:
    TurdPolishAudioProcessor& proc;
    std::array<ConsoleButton, turdpolish::moduleCount> buttons;
    std::array<bool, turdpolish::moduleCount> enabled {};
    turdpolish::ModuleOrder order = turdpolish::defaultModuleOrder;
    juce::Label noiseCleanupLabel, speechClarityLabel, voiceLevelLabel;
    juce::ComboBox noiseCleanupChoice, speechClarityChoice;
    ConsoleSlider voiceLevelSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> voiceLevelAttachment;
};

// Interactive EQ response and controls for the selected band.
class VisualEq : public juce::Component, private juce::Timer
{
public:
    explicit VisualEq (TurdPolishAudioProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void selectBand (int);
    void setNodeValue (const char*, float);
    void enableSelectedExtra();
    float value (const char*) const;
    float xForHz (float) const;
    float hzForX (float) const;
    float yForDb (float) const;
    void setFromPoint (juce::Point<float>);
    juce::Rectangle<float> plotBounds() const;
    TurdPolishAudioProcessor& proc;
    int selected = 1;
    int hoveredRegion = -1;
    bool dragging = false;
    ConsoleSlider frequency, gain, width;
    juce::ComboBox bandSelector;
    juce::ToggleButton extraEnabled;
    juce::Label frequencyLabel, gainLabel, widthLabel, hint;
    std::array<float, 22> lastValues {};
};

class CompressorCurve : public juce::Component, private juce::Timer
{
public:
    explicit CompressorCurve (TurdPolishAudioProcessor&);
    void paint (juce::Graphics&) override;
    static constexpr int height = 184;

private:
    void timerCallback() override;
    void refresh();
    float reductionAt (float input) const;
    float makeupGain() const noexcept { return params.compEnabled ? params.compMakeupDb : 0.0f; }

    TurdPolishAudioProcessor& proc;
    turdpolish::ChainParams params;
    bool hasParams = false;
};

class DeEsserCurve : public juce::Component, private juce::Timer
{
public:
    explicit DeEsserCurve (TurdPolishAudioProcessor&);
    void paint (juce::Graphics&) override;
    static constexpr int width = 430;
    static constexpr int graphHeight = 66;
    static constexpr int height = 94;

private:
    void timerCallback() override;
    void refresh();

    TurdPolishAudioProcessor& proc;
    turdpolish::ChainParams params;
    float liveGrDb = 0.0f;
    bool hasParams = false;
};

class ModulePanel : public CardComponent
{
public:
    ModulePanel (TurdPolishAudioProcessor& proc, const juce::String& groupName,
                 const juce::String& desc);

    void resized() override;
    void paint (juce::Graphics& g) override;
    int getMinimumHeight() const noexcept
    {
        if (visualEq) return 360;
        const int rows = juce::jmax (1, ((int) controls.size() + cols - 1) / cols);
        const int controlTop = group == "Pitch Correction" ? 118
            : (group == "De-Esser" ? 74 : 94);
        const int bottomReserve = group == "De-Esser" ? 8 : 24;
        const int controlHeight = 112;
        const int extraH = (compressorCurve != nullptr ? CompressorCurve::height + 10 : 0)
                         + (deEsserCurve != nullptr ? DeEsserCurve::height + 4 : 0);
        return controlTop + rows * controlHeight + (rows > 1 ? (rows - 1) * 8 : 0) + extraH + bottomReserve;
    }

private:
    struct Control
    {
        juce::Label label;
        ConsoleSlider slider;
        std::unique_ptr<juce::ComboBox> choice;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> choiceAttach;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };

    std::unique_ptr<VisualEq> visualEq;
    std::unique_ptr<CompressorCurve> compressorCurve;
    std::unique_ptr<DeEsserCurve> deEsserCurve;
    juce::String group;
    juce::String description;
    juce::String enableParamId;
    bool hasEnable = false;
    int cols = 4;

    juce::ToggleButton enableButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enableAttach;
    juce::ToggleButton singingEnableButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> singingEnableAttach;
    std::vector<std::unique_ptr<Control>> controls;
};

class FooterBar : public juce::Component
{
public:
    void setTexts (const juce::String& leftText, const juce::String& rightText,
                   juce::Colour rightColour, bool calibrationTakesCleared = false);
    void paint (juce::Graphics& g) override;

private:
    juce::String left, right;
    juce::Colour rightColour { mfui::kAccent };
    bool calibrationTakesCleared = false;
};

//==============================================================================
/** Full-editor modal overlay guiding the user through calibration:
    step intro (Ready / Skip), 3-2-1 countdown, live recording with script,
    and the "Making your microphone sound dreamy..." analyzing screen. */
class CalibrationModal : public juce::Component
{
public:
    enum class Mode { hidden, prep, countdown, recording, takeManagement, analyzing, complete };

    explicit CalibrationModal (TurdPolishAudioProcessor& proc);

    std::function<void()> onReady;
    std::function<void()> onSkip;
    std::function<void()> onStop;
    std::function<void()> onCancel;
    std::function<void (int)> onTakeAction;
    std::function<void (juce::Component&)> onChangeMic;
    std::function<void()> onDone;

    void setState (Mode mode,
                   turdpolish::CalibrationTake take,
                   int countdownRemaining,
                   float recordProgress,
                   int targetSeconds,
                   const juce::String& errorText,
                   bool canSkip,
                   bool isRecalibrate);
    void setMicrophoneInfo (const juce::String& micName, bool allowChange);
    void setCompletionInfo (const juce::String& subtitle, double remainingSeconds, double totalSeconds = 10.0);

    Mode getMode() const noexcept { return mode; }
    turdpolish::CalibrationTake getTake() const noexcept { return take; }

    void resized() override;
    void paint (juce::Graphics& g) override;

private:
    TurdPolishAudioProcessor& proc;
    Mode mode = Mode::hidden;
    turdpolish::CalibrationTake take = turdpolish::CalibrationTake::noise;
    int countdown = 0;
    float progress = 0.0f;
    int targetSecs = 4;
    juce::String error;
    bool skipAllowed = true;
    bool recalibrate = false;
    double animStartMs = 0.0;
    juce::String activeMicName;
    bool canChangeMic = false;
    juce::String completionSubtitle;
    double completeRemainingSec = 10.0;
    double completeTotalSec = 10.0;

    ConsoleButton readyButton, skipButton, stopButton, cancelButton, closeButton;
    ConsoleButton retakeNoiseButton, retakeSpeechButton, captureLoudButton, skipLoudButton;
    ConsoleButton changeMicButton, doneButton;
    juce::Rectangle<int> cardBounds;
};

//==============================================================================
class TurdPolishAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit TurdPolishAudioProcessorEditor (TurdPolishAudioProcessor& p);
    ~TurdPolishAudioProcessorEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;
    /** Switches the right-hand processor panel and highlights the chain row. */
    void selectModule (int index);

private:
    enum class CalPhase { idle, prep, countdown, recording, loudChoice, analyzing, complete };

    void timerCallback() override;
    void startStopCalibration();
    void confirmReset();
    void resetAllParameters();
    void choosePreset (bool save);
    void savePresetToLibrary (int pinSlot = -1);
    void deleteUserPreset (const juce::File& file);
    std::vector<float> captureHistory() const;
    void pollHistory (double now);
    void commitHistory();
    void moveHistory (int direction);
    std::vector<std::vector<float>> historyStates;
    std::vector<float> pendingHistory;
    size_t historyIndex = 0;
    double historyChangedAt = 0, nextHistoryPoll = 0;
    void checkForUpdates();
    void startGuidedCalibration();
    void enterStepPrep (turdpolish::CalibrationTake take, const juce::String& errorMessage = {});
    void startStepCountdown();
    void skipCurrentStep();
    void cancelGuidedCalibration();
    void beginCalibrationTake (turdpolish::CalibrationTake take);
    void enterLoudChoice();
    void handleGuidedAction (int action);
    void beginGuidedAnalysis (bool reapplyReference);
    void setCalibrationPhase (CalPhase phase)
    {
        calPhase = phase;
        processor.setGuidedCalibrationUiBusy (phase != CalPhase::idle);
    }
    void finishGuidedAnalysis();
    void dismissCalibrationComplete();
    void failCalibrationTake (const juce::String& message, bool toLoudChoice);
    void showGuidedRecording();
    void updateCalibrationModal();
    void setCalibrateIdle();
    void setCalibrateRecording();
    void setCalibrateLoudChoice();
    void setCalibrateAnalyzing();
    void updatePresetView();
    void showPresetMenu();
    void applyPinnedPresetSlot (int slot);
    void updatePanelVisibility();
    void setAnalysisExpanded (bool expanded);
    void revealPanel (const DisclosureButton&, int belowHeader);
    void updateMicStatus();
    void chooseReference();
    void chooseSessionWav (bool continueToReference);
    void captureReferenceSource();
    void startQuickVoiceTest();
    void showReferenceStatus (juce::String text, double durationMs = 8000.0);

    class ConsolePage : public juce::Component
    {
    public:
        explicit ConsolePage (TurdPolishAudioProcessorEditor& editor) : owner (editor) {}
        void paint (juce::Graphics&) override;

    private:
        TurdPolishAudioProcessorEditor& owner;
    };

    TurdPolishAudioProcessor& processor;
    ConsoleLookAndFeel lnf;
    juce::TooltipWindow tooltips;
    ConsolePage consolePage { *this };
    juce::Viewport consoleViewport { "TurdPolish controls" };
    ChainStripViewport chainViewport { "Signal chain modules" };
    ConsoleButton helpButton, presetButton, resetButton, calibrateButton, recalibrateButton, referenceButton;
    std::array<ConsoleButton, 2> pinnedPresetButtons;
    std::array<ConsoleButton, 2> pinnedPresetSaveButtons;
    ConsoleButton muteMicButton, micCheckButton, shortcutsButton, utilityButton;
    ConsoleButton chainAddButton, chainGlobalButton, chainResetButton;
    RouteStatusLabel micStatusLabel;
    juce::Label presetModifiedBadge;
    StandaloneMicStatus micStatus;
    double nextMicStatusRefresh = 0.0;
    std::unique_ptr<juce::ParameterAttachment> muteMicAttachment;
    PresetStatusCard presetStatus;
    std::unique_ptr<juce::FileChooser> presetChooser;
    double presetFlashUntil = 0.0;
    // The pointer is read and written only on the message thread.
    struct UpdateCheckTarget { TurdPolishAudioProcessorEditor* editor = nullptr; };
    std::shared_ptr<UpdateCheckTarget> updateCheckTarget = std::make_shared<UpdateCheckTarget>();
    bool updateCheckRunning = false;
    std::unique_ptr<juce::FileChooser> referenceChooser;
    std::unique_ptr<juce::FileChooser> sessionChooser;
    juce::Label referenceUnavailable;
    bool referenceAfterImport = false;
    double referenceCaptureDeadline = 0.0;
    bool quickTestCaptureActive = false;
    bool quickTestAfterImport = false;
    double quickTestCaptureDeadline = 0.0;
    juce::String referenceStatus;
    double referenceStatusUntil = 0;
    AnalyzerCard analyzer;
    MeterCard meters;
    SessionBar sessionBar;
    DisclosureButton analysisHeader { "Analyze & compare", "Live graph, Before/After and Reference Match" };
    DisclosureButton processingHeader { "Sound controls", "Gate, EQ, compressor and more" };
    SignalChainBar chain;
    ChainCard effectsChain;
    CardComponent chainRailFrame;
    juce::Label chainRailTitle;
    ConsoleButton chainOrderButton;
    ChainOverview chainOverview;
    FooterBar footer;
    std::vector<std::unique_ptr<ModulePanel>> modules;
    CalibrationModal calModal;
    int selectedModule = 0;

    CalPhase calPhase = CalPhase::idle;
    turdpolish::CalibrationTake calTake = turdpolish::CalibrationTake::speech;
    int calWaitTicks = 0;
    double calCountdownEndMs = 0.0;
    int calLastCountdownSec = 0;
    double calCompleteEndMs = 0.0;
    juce::String calCompleteSubtitle;
    bool calIsRecalibrate = false;
    juce::String calModalError;
    double resetFlashUntilMs = 0.0;
    bool calibrationTakesWerePresent = false;
    bool calibrationTakesInvalidated = false;
    bool beforeState = false;
    juce::uint64 paramSignature = 0;
    double paramDirtyAtMs = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TurdPolishAudioProcessorEditor)
};
