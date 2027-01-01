#include "PluginEditor.h"
#include "ReleaseCheck.h"
#include "FactoryPresets.h"
#include "PresetCatalog.h"
#include "ReleaseVersion.h"
#include <BinaryData.h>
#include <algorithm>
#include <cstring>
#include <iterator>
#include <utility>

using namespace turdpolish;
using namespace mfui;

namespace
{
const juce::String kDot = juce::String::fromUTF8 (" \xC2\xB7 ");
const juce::String kDash = juce::String::fromUTF8 (" \xE2\x80\x94 ");
constexpr const char* chainGroups[] = { "Gate", "Denoise", "Plosive Filter", "De-Click", "Clarity",
    "Room Echo Reduction", "EQ", "Dynamic EQ", "Compressor", "De-Esser", "Gain Rider",
    "Pitch Correction", "Voice FX", "Reverb", "Limiter", "Global" };
constexpr int numEffects = (int) std::size (chainGroups) - 1;
constexpr auto levelMatchHelp = "Evens out the loudness of Before and After so you can compare how "
                                "the processing sounds at similar volume during session playback.";
void drawCentredInk (juce::Graphics& g, const juce::Font& font, const juce::String& text,
                     juce::Rectangle<float> area, juce::Justification alignment = juce::Justification::centred)
{
    if (text.isEmpty() || area.isEmpty()) return;

    juce::GlyphArrangement glyphs;
    glyphs.addFittedText (font, text, area.getX(), area.getY(), area.getWidth(), area.getHeight(),
                          alignment, 1, 0.8f);
    juce::Path letters;
    glyphs.createPath (letters);
    const auto ink = letters.getBounds();
    const float xOffset = alignment.testFlags (juce::Justification::horizontallyCentred)
        ? area.getCentreX() - ink.getCentreX() : 0.0f;
    g.fillPath (letters, juce::AffineTransform::translation (xOffset, area.getCentreY() - ink.getCentreY()));
}

juce::String fitDevicePair (juce::String input, juce::String output, const juce::Font& font, float width)
{
    const auto arrow = juce::String::fromUTF8 (" \xE2\x86\x92 ");
    const auto ellipsis = juce::String::fromUTF8 ("\xE2\x80\xA6");
    if (input.isEmpty()) input = "Host input";
    if (output.isEmpty()) output = "Plugin output";
    if (input.containsIgnoreCase ("USB")) input = "USB Mic";
    else if (input.containsIgnoreCase ("microphone")) input = "Mic";
    if (output.containsIgnoreCase ("CABLE Input")) output = "CABLE Input";
    else if (output.containsIgnoreCase ("CABLE Output")) output = "CABLE Output";
    auto text = [&] { return input + arrow + output; };
    while (juce::GlyphArrangement::getStringWidth (font, text()) > width
           && (input.length() > 5 || output.length() > 5))
    {
        if (input.length() >= output.length() && input.length() > 5)
            input = input.dropLastCharacters (input.endsWith (ellipsis) ? 2 : 1) + ellipsis;
        else if (output.length() > 5)
            output = output.dropLastCharacters (output.endsWith (ellipsis) ? 2 : 1) + ellipsis;
    }
    return text();
}

juce::StringArray choiceLabels (const char* id)
{
    if (std::strcmp (id, pid::noiseMode) == 0) return { "Balanced", "Fan", "Keyboard", "Room" };
    if (std::strcmp (id, pid::pitchKey) == 0) return { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (std::strcmp (id, pid::pitchScale) == 0) return { "Chromatic", "Major", "Minor" };
    if (std::strcmp (id, pid::fxMode) == 0) return { "Off", "Radio", "Telephone", "Robot", "Cinematic" };
    if (std::strcmp (id, pid::chainOrder) == 0) return { "EQ > Comp > De-Esser", "EQ > De-Esser > Comp",
        "Comp > EQ > De-Esser", "Comp > De-Esser > EQ", "De-Esser > EQ > Comp", "De-Esser > Comp > EQ" };
    return {};
}

// Only an explicit menu choice changes the effect's enable parameter. Host state
// updates can still update the combo without changing another parameter.
class FxChoiceBox final : public juce::ComboBox
{
public:
    std::function<void (int)> onChoice;
    void showPopup() override
    {
        juce::PopupMenu menu;
        menu.setLookAndFeel (&getLookAndFeel());
        for (int i = 0; i < getNumItems(); ++i)
            menu.addItem (getItemId (i), getItemText (i), true, getSelectedItemIndex() == i);
        juce::Component::SafePointer<FxChoiceBox> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int id)
        {
            if (safe == nullptr || id == 0) return;
            safe->setSelectedId (id, juce::sendNotificationSync);
            if (safe->onChoice) safe->onChoice (id);
        });
    }
};

const char* enableParamForGroup (const juce::String& g)
{
    if (g == "Gate") return pid::gateEnabled;
    if (g == "Denoise") return pid::nrEnabled;
    if (g == "EQ") return pid::eqEnabled;
    if (g == "Plosive Filter") return pid::plosiveEnabled;
    if (g == "De-Click") return pid::clickEnabled;
    if (g == "Clarity") return pid::clarityEnabled;
    if (g == "Room Echo Reduction") return pid::echoEnabled;
    if (g == "Pitch Correction") return pid::pitchEnabled;
    if (g == "Voice FX") return pid::fxEnabled;
    if (g == "Dynamic EQ") return pid::dynamicEqEnabled;
    if (g == "Gain Rider") return pid::riderEnabled;
    if (g == "Compressor") return pid::compEnabled;
    if (g == "De-Esser") return pid::deessEnabled;
    if (g == "Reverb") return pid::reverbEnabled;
    if (g == "Limiter") return pid::limiterEnabled;
    return nullptr;
}

juce::String descriptionForGroup (const juce::String& g)
{
    if (g == "Gate")
        return "Reduce background noise between phrases. Adjust the opening and closing response to keep speech natural.";
    if (g == "Denoise")
        return "Denoise estimates background noise automatically. Calibration can provide a recorded noise profile. Raise Amount for a quieter background, or lower it if speech sounds watery.";
    if (g == "EQ")
        return "High-pass filter and four peaking bands. Adjust the tone directly or use calibration to suggest settings.";
    if (g == "Plosive Filter") return "Reduces low-frequency bursts from P and B sounds. Increase Amount for stronger protection.";
    if (g == "De-Click") return "Suppresses isolated sample spikes. Higher sensitivity can affect bright consonants.";
    if (g == "Clarity") return "Adds a gentle presence boost for speech intelligibility.";
    if (g == "Room Echo Reduction") return "Attenuates decaying room tails. Use a light setting to preserve natural word endings.";
    if (g == "Pitch Correction") return "Corrects monophonic singing toward the selected scale. Enabled processing adds 40 ms of latency.";
    if (g == "Voice FX") return "Choose a character effect and blend it with the original voice.";
    if (g == "Dynamic EQ")
        return "Cuts a frequency range only when its band level exceeds the threshold. Start with a low-mid frequency and adjust Max cut to taste.";
    if (g == "Gain Rider")
        return "Slowly adjusts speech level toward Target. Noise floor prevents boosting quiet background sound. Max gain limits both boost and cut.";
    if (g == "Compressor")
        return "Evens out level differences so quiet words stay audible. Adjust threshold, ratio and makeup directly or use calibration for a starting point.";
    if (g == "De-Esser")
        return "Dynamic attenuation above the chosen frequency. Adjust the frequency, threshold and maximum reduction directly.";
    if (g == "Reverb")
        return "Adds a short, soft room sound. Start at 5% Dry/Wet and raise Size for a slightly longer decay.";
    if (g == "Limiter")
        return "Lookahead peak limiter at the end of the chain. Ceiling sets the final peak limit.";
    if (g == "Global")
        return "Input trim drives the chain before the gate. Output trim sets the level going into the reverb and final limiter.";
    return {};
}

float textW (const juce::Font& f, const juce::String& s)
{
    return juce::GlyphArrangement::getStringWidth (f, s);
}

juce::String formatMeterDb (float db)
{
    if (db <= -90.0f) return "< -90 dBFS";
    return juce::String (db, 1) + " dBFS";
}

juce::String formatSeconds (double seconds)
{
    return juce::String (juce::jmax (0.0, seconds), 1);
}

uint64_t computeParameterSignature (TurdPolishAudioProcessor& p)
{
    uint64_t h = 1469598103934665603ull;
    h ^= p.getAPVTS().getRawParameterValue (pid::singingEnabled)->load() > 0.5f
        ? (uint64_t) (p.getAPVTS().getRawParameterValue (pid::singingMix)->load() * 1000000.0f) + 1 : 0;
    h *= 1099511628211ull;
    h ^= p.getReferenceRevision();
    h *= 1099511628211ull;
    for (auto* param : p.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            const auto& id = ranged->getParameterID();
            if (id == pid::monitorEnabled || id == pid::compareDry || id == pid::compareMatch
                || id == pid::liveBypass)
                continue;
            const uint64_t v = (uint64_t) std::llround ((double) ranged->getValue() * 1000000.0);
            h ^= v + 0x9e3779b97f4a7c15ull + (h << 6) + (h >> 2);
            h *= 1099511628211ull;
        }
    if (auto result = p.getLatestResult())
    {
        h ^= (uint64_t) (uintptr_t) result.get();
        h *= 1099511628211ull;
    }
    return h;
}

void drawDashedLine (juce::Graphics& g, float x0, float x1, float y, float dash, float gap, float thickness, juce::Colour c)
{
    g.setColour (c);
    for (float x = x0; x < x1; x += dash + gap)
        g.drawLine (x, y, std::min (x + dash, x1), y, thickness);
}
} // namespace

//==============================================================================
KnobValueLabel::KnobValueLabel()
{
    setJustificationType (juce::Justification::centred);
    setFont (numFont (12.0f, false));
    setColour (juce::Label::textColourId, kText);
    setColour (juce::Label::backgroundColourId, kInset);
    setColour (juce::Label::outlineColourId, kInsetBorder);
    setColour (juce::Label::backgroundWhenEditingColourId, juce::Colours::transparentBlack);
    setColour (juce::Label::outlineWhenEditingColourId, juce::Colours::transparentBlack);
    setColour (juce::TextEditor::highlightColourId, kAccentFill);
    setColour (juce::TextEditor::highlightedTextColourId, kText);
    setColour (juce::CaretComponent::caretColourId, kAccentLight);
}

void KnobValueLabel::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    const float radius = 6.0f;
    g.setColour (findColour (juce::Label::backgroundColourId));
    g.fillRoundedRectangle (b, radius);
    g.setColour (isBeingEdited() ? kAccent : findColour (juce::Label::outlineColourId));
    g.drawRoundedRectangle (b, radius, 1.0f);
    if (! isBeingEdited())
    {
        g.setColour (findColour (juce::Label::textColourId));
        drawCentredInk (g, getFont(), getText(), b.reduced (4.0f, 0.0f));
    }
}

//==============================================================================
ConsoleLookAndFeel::ConsoleLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, kInset);
    setColour (juce::ComboBox::outlineColourId, kInsetBorder);
    setColour (juce::ComboBox::textColourId, kText);
    setColour (juce::ComboBox::arrowColourId, kTextDim);
    setColour (juce::ComboBox::focusedOutlineColourId, kAccentDeep);
    setColour (juce::PopupMenu::backgroundColourId, kCard);
    setColour (juce::PopupMenu::textColourId, kTextSoft);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, kAccentFill);
    setColour (juce::PopupMenu::highlightedTextColourId, kAccent);
    setColour (juce::TooltipWindow::backgroundColourId, kCard);
    setColour (juce::TooltipWindow::textColourId, kTextSoft);
    setColour (juce::TooltipWindow::outlineColourId, kCardBorder);
    setColour (juce::Slider::backgroundColourId, kTrack);
    setColour (juce::Slider::trackColourId, kAccent);
    setColour (juce::Slider::thumbColourId, kText);
    setColour (juce::AlertWindow::backgroundColourId, kCard);
    setColour (juce::AlertWindow::outlineColourId, kCardBorder);
    setColour (juce::AlertWindow::textColourId, kText);
    setColour (juce::TextButton::buttonColourId, kControl);
    setColour (juce::TextButton::textColourOffId, kText);
}

juce::Rectangle<int> ConsoleLookAndFeel::getTooltipBounds (const juce::String& text,
                                                         juce::Point<int> mousePosition,
                                                         juce::Rectangle<int> parentArea)
{
    return juce::LookAndFeel_V4::getTooltipBounds (text, mousePosition, parentArea)
        .expanded (8, 5).constrainedWithin (parentArea);
}

void ConsoleLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                           juce::Slider& slider)
{
    const float size = std::min (64.0f, (float) std::min (width, height));
    // Keep the 64 px dial box at the top of the rotary area. The remaining
    // reserved space is used by ModulePanel for the caption below the cap.
    const auto square = juce::Rectangle<float> ((float) x + ((float) width - size) * 0.5f,
                                                (float) y, size, size);
    const auto centre = square.getCentre();
    const float scale = size / 64.0f;
    const float thick = juce::jlimit (2.4f, 3.5f, 3.5f * scale);
    const float arcR = std::min (28.0f, size * 0.5f - 1.0f);
    const float bodyR = std::min (22.0f, std::max (4.0f, arcR - thick * 0.5f - 2.0f));
    const bool enabled = slider.isEnabled();
    const bool hovered = enabled && slider.isMouseOverOrDragging();
    const bool focused = enabled && slider.hasKeyboardFocus (false);

    // Layer a restrained bevel and face gradient inside the 44 px cap.
    const auto cap = juce::Rectangle<float> (centre.x - bodyR, centre.y - bodyR,
                                              bodyR * 2.0f, bodyR * 2.0f);
    g.setColour (enabled ? kTrack : kBg);
    g.fillEllipse (cap);
    const auto face = cap.reduced (1.2f * scale);
    const auto faceTop = enabled ? kControl.brighter (0.32f) : kControl;
    const auto faceBottom = enabled ? kControl.darker (0.02f) : kBg;
    g.setGradientFill (juce::ColourGradient (faceTop, centre.x - bodyR * 0.38f,
                                              centre.y - bodyR * 0.48f,
                                              faceBottom, centre.x + bodyR * 0.62f,
                                              centre.y + bodyR * 0.72f, true));
    g.fillEllipse (face);
    g.setColour (enabled ? kCardBorder : kTrack);
    g.drawEllipse (face, 0.9f * scale);
    g.setColour (kText.withAlpha (enabled ? 0.08f : 0.025f));
    g.drawEllipse (face.reduced (2.6f * scale), 0.7f * scale);
    if (hovered || focused)
    {
        g.setColour (kAccent.withAlpha (focused ? 0.48f : 0.28f));
        g.drawEllipse (cap.expanded (2.2f * scale), focused ? 1.5f * scale : 1.2f * scale);
    }

    // Subtle studio tick marks around the dial perimeter.
    {
        const float tickInner = arcR + 2.8f * scale;
        const float tickOuter = arcR + 4.4f * scale;
        g.setColour (kCardBorder.brighter (0.18f));
        for (int ti = 0; ti <= 10; ++ti)
        {
            const float ta = rotaryStartAngle + ((float) ti / 10.0f) * (rotaryEndAngle - rotaryStartAngle);
            const float sx = std::sin (ta), cy = -std::cos (ta);
            g.drawLine (centre.x + sx * tickInner, centre.y + cy * tickInner,
                        centre.x + sx * tickOuter, centre.y + cy * tickOuter,
                        ti == 0 || ti == 5 || ti == 10 ? 1.2f * scale : 0.8f * scale);
        }
    }

    // outer arc track
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (kTrack);
    g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float angle = rotaryStartAngle + juce::jlimit (0.0f, 1.0f, sliderPos) * (rotaryEndAngle - rotaryStartAngle);
    if (angle > rotaryStartAngle + 0.02f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, rotaryStartAngle, angle, true);
        g.setColour (enabled ? (hovered || focused ? kAccentLight : kAccent) : kTextMuted);
        g.strokePath (value, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Radial indicator tick on the metallic dial cap aligned with the live angle.
    {
        const float sx = std::sin (angle), cy = -std::cos (angle);
        juce::Path pointer;
        pointer.startNewSubPath (centre.x + sx * (bodyR * 0.36f), centre.y + cy * (bodyR * 0.36f));
        pointer.lineTo (centre.x + sx * (bodyR * 0.78f), centre.y + cy * (bodyR * 0.78f));
        g.setColour (enabled ? kText : kTextMuted);
        g.strokePath (pointer, juce::PathStrokeType (1.8f * scale, juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
    }

    // The 4 px marker follows the live arc value.
    const juce::Point<float> p (centre.x + std::sin (angle) * arcR, centre.y - std::cos (angle) * arcR);
    const float dotR = 2.0f * scale;
    g.setColour (enabled ? kText : kTextMuted);
    g.fillEllipse (p.x - dotR, p.y - dotR, dotR * 2.0f, dotR * 2.0f);
}

void ConsoleLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                           float sliderPos, float minSliderPos, float maxSliderPos,
                                           juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (! slider.isHorizontal())
    {
        juce::LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos,
                                                minSliderPos, maxSliderPos, style, slider);
        return;
    }

    const float cy = (float) y + (float) height * 0.5f;
    const auto track = juce::Rectangle<float> ((float) x, cy - 2.0f, (float) width, 4.0f);
    g.setColour (kTrack);
    g.fillRoundedRectangle (track, 2.0f);

    const float endX = juce::jlimit (track.getX(), track.getRight(), sliderPos);
    if (endX > track.getX() + 0.5f)
    {
        g.setColour (slider.isEnabled() ? kAccent : kTextMuted);
        g.fillRoundedRectangle (track.withRight (endX), 2.0f);
    }

    const float thumbD = 14.0f;
    const auto thumb = juce::Rectangle<float> (sliderPos - thumbD * 0.5f, cy - thumbD * 0.5f,
                                               thumbD, thumbD);
    g.setColour (slider.isEnabled() ? kText : kTextMuted);
    g.fillEllipse (thumb);
    g.setColour (kDark);
    g.drawEllipse (thumb.reduced (1.0f), 2.0f);
}

juce::Label* ConsoleLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* l = new KnobValueLabel();
    l->setColour (juce::Label::textColourId, slider.isColourSpecified (juce::Slider::textBoxTextColourId)
        ? slider.findColour (juce::Slider::textBoxTextColourId) : kText);
    l->setColour (juce::Label::textWhenEditingColourId, l->findColour (juce::Label::textColourId));
    l->setColour (juce::Label::backgroundColourId, slider.isColourSpecified (juce::Slider::textBoxBackgroundColourId)
        ? slider.findColour (juce::Slider::textBoxBackgroundColourId) : kInset);
    l->setColour (juce::Label::outlineColourId, slider.isColourSpecified (juce::Slider::textBoxOutlineColourId)
        ? slider.findColour (juce::Slider::textBoxOutlineColourId) : kInsetBorder);
    l->setJustificationType (juce::Justification::centred);
    l->setFont (numFont (12.0f, false));
    l->setText (slider.getTextFromValue (slider.getValue()), juce::dontSendNotification);
    return l;
}

void ConsoleLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                           bool highlighted, bool down)
{
    const float pw = 34.0f, ph = 18.0f;
    const auto area = button.getLocalBounds().toFloat();
    const auto pill = juce::Rectangle<float> (area.getX(), area.getCentreY() - ph * 0.5f, pw, ph);
    const bool on = button.getToggleState();

    const auto fill = on ? kAccent : kTrack;
    g.setColour (down ? fill.darker (0.18f) : highlighted ? fill.brighter (0.13f) : fill);
    g.fillRoundedRectangle (pill, ph * 0.5f);

    const float kr = ph - 4.0f;
    const float kx = on ? pill.getRight() - kr - 2.0f : pill.getX() + 2.0f;
    g.setColour (on ? juce::Colours::white : kTextSoft);
    g.fillEllipse (kx, pill.getY() + 2.0f, kr, kr);

    g.setColour (kTextSoft);
    drawCentredInk (g, uiFont (12.0f, false), button.getButtonText(),
                juce::Rectangle<float> (pill.getRight() + 8.0f, area.getY(), area.getWidth() - pw - 8.0f, area.getHeight()),
                juce::Justification::centredLeft);
    if (button.hasKeyboardFocus (true))
    {
        g.setColour (kAccentLight);
        g.drawRoundedRectangle (area.reduced (0.5f), 6.0f, 1.5f);
    }
}

void ConsoleLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                       int, int, int, int, juce::ComboBox& box)
{
    const auto b = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
    const float corner = juce::jmin (6.0f, b.getHeight() * 0.5f);
    g.setColour (kInset);
    g.fillRoundedRectangle (b, corner);
    const bool focused = box.hasKeyboardFocus (true);
    g.setColour (focused ? kAccentLight : box.isMouseOver() ? kAccentDeep : kInsetBorder);
    g.drawRoundedRectangle (b, corner, focused ? 1.8f : 1.0f);

    const auto arrow = juce::Rectangle<float> (b.getRight() - 22.0f, b.getCentreY() - 5.0f, 12.0f, 10.0f);
    juce::Path p;
    p.startNewSubPath (arrow.getX(), arrow.getY() + 2.5f);
    p.lineTo (arrow.getCentreX(), arrow.getY() + 7.0f);
    p.lineTo (arrow.getRight(), arrow.getY() + 2.5f);
    g.setColour (kTextSoft);
    g.strokePath (p, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font ConsoleLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return uiFont (13.0f, true);
}

juce::Font ConsoleLookAndFeel::getPopupMenuFont()
{
    return uiFont (13.0f, false);
}

void ConsoleLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int width, int height)
{
    g.fillAll (kBg);
    const auto bounds = juce::Rectangle<float> (0.5f, 0.5f,
        juce::jmax (0.0f, (float) width - 1.0f), juce::jmax (0.0f, (float) height - 1.0f));
    g.setColour (kControl);
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (kCardBorder);
    g.drawRoundedRectangle (bounds, 8.0f, 1.0f);
}

void ConsoleLookAndFeel::drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area,
                                            bool isSeparator, bool isActive, bool isHighlighted,
                                            bool isTicked, bool hasSubMenu, const juce::String& text,
                                            const juce::String& shortcutKeyText, const juce::Drawable* icon,
                                            const juce::Colour* textColour)
{
    if (isSeparator)
    {
        g.setColour (kCardBorder.withAlpha (0.8f));
        g.drawHorizontalLine (area.getCentreY(), (float) area.getX() + 10.0f,
                              (float) area.getRight() - 10.0f);
        return;
    }

    const auto row = area.toFloat().reduced (3.0f, 1.0f);
    if (isHighlighted && isActive)
    {
        g.setColour (kAccentFill);
        g.fillRoundedRectangle (row, 5.0f);
        g.setColour (kAmberBorder);
        g.drawRoundedRectangle (row.reduced (0.5f), 5.0f, 1.0f);
    }

    const auto ink = textColour != nullptr ? *textColour : (isActive ? kText : kTextMuted);
    const float centreY = row.getCentreY();
    const float left = row.getX() + 12.0f;
    if (isTicked)
    {
        juce::Path tick;
        tick.startNewSubPath (left, centreY);
        tick.lineTo (left + 3.2f, centreY + 3.2f);
        tick.lineTo (left + 9.0f, centreY - 4.0f);
        g.setColour (isActive ? kAccent : kTextDim);
        g.strokePath (tick, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));
    }
    if (icon != nullptr)
        icon->drawWithin (g, juce::Rectangle<float> (left, centreY - 8.0f, 16.0f, 16.0f),
                          juce::RectanglePlacement::centred, 1.0f);

    const float textLeft = left + 18.0f;
    const float submenuSpace = hasSubMenu ? 18.0f : 0.0f;
    const float shortcutWidth = shortcutKeyText.isNotEmpty() ? 58.0f : 0.0f;
    auto labelArea = juce::Rectangle<float> (textLeft, row.getY(),
        juce::jmax (0.0f, row.getRight() - textLeft - shortcutWidth - submenuSpace - 8.0f), row.getHeight());
    g.setColour (ink);
    g.setFont (uiFont (13.0f, false));
    g.drawFittedText (text, labelArea.toNearestInt(), juce::Justification::centredLeft, 1, 0.9f);

    if (shortcutKeyText.isNotEmpty())
    {
        g.setColour (kTextDim);
        g.setFont (uiFont (11.0f, false));
        g.drawFittedText (shortcutKeyText,
            juce::Rectangle<float> (row.getRight() - shortcutWidth - submenuSpace - 4.0f, row.getY(),
                                    shortcutWidth, row.getHeight()).toNearestInt(),
            juce::Justification::centredRight, 1, 0.9f);
    }

    if (hasSubMenu)
    {
        const float x = row.getRight() - 11.0f;
        juce::Path arrow;
        arrow.startNewSubPath (x - 2.5f, centreY - 4.0f);
        arrow.lineTo (x + 1.5f, centreY);
        arrow.lineTo (x - 2.5f, centreY + 4.0f);
        g.setColour (kTextSoft);
        g.strokePath (arrow, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }
}

void ConsoleLookAndFeel::getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator,
                                                     int standardMenuItemHeight,
                                                     int& idealWidth, int& idealHeight)
{
    if (isSeparator)
    {
        idealHeight = 9;
        idealWidth = juce::jmax (idealWidth, 120);
        return;
    }
    const auto font = uiFont (13.0f, false);
    idealWidth = juce::jmax (idealWidth, juce::roundToInt (
        juce::GlyphArrangement::getStringWidth (font, text) + 52.0f));
    idealHeight = juce::jmax (32, standardMenuItemHeight);
}

//==============================================================================
ConsoleButton::ConsoleButton (const juce::String& text)
    : juce::TextButton (text)
{
    setWantsKeyboardFocus (true);
}

void ConsoleSlider::paint (juce::Graphics& g)
{
    juce::Slider::paint (g);
    if (hasKeyboardFocus (true))
    {
        g.setColour (kAccentLight);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1.0f), 6.0f, 1.5f);
    }
}

void PresetStatusCard::setStatus (juce::String name, juce::String effects)
{
    if (name.isEmpty()) name = "Custom";
    if (effects.isEmpty()) effects = "No effects active";
    if (presetName == name && activeEffects == effects) return;
    presetName = std::move (name);
    activeEffects = std::move (effects);
    setTooltip ("Current preset: " + presetName + "\nActive effects: " + activeEffects);
    repaint();
}

void PresetStatusCard::paint (juce::Graphics& g)
{
    CardComponent::paint (g);
    auto bounds = getLocalBounds().reduced (14, 6);
    g.setColour (kTextDim);
    g.setFont (capsFont (9.5f));
    g.drawText ("CURRENT PRESET", bounds.removeFromTop (15), juce::Justification::centredLeft, false);
    g.setColour (kText);
    g.setFont (uiFont (13.0f, true));
    g.drawText (presetName, bounds.removeFromTop (20), juce::Justification::centredLeft, false);
    g.setColour (kTextSoft);
    g.setFont (uiFont (10.5f));
    g.drawFittedText (juce::String ("Active effects") + kDot + activeEffects, bounds,
                      juce::Justification::centredLeft,
                      1, 0.9f);
}

void ConsoleButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    const float corner = glyph == Glyph::close ? b.getHeight() * 0.5f
                                              : juce::jlimit (0.0f, juce::jmin (6.0f, b.getHeight() * 0.5f), radius);
    const bool on = getToggleState();
    const bool enabled = isEnabled();
    auto base = on ? onFill : fill;
    const bool primary = fill == kAccent || (on && onFill == kAccent);
    if (! enabled)
        base = kHover;
    else if (down && primary)
        base = kAccentDeep;
    else if (highlighted && primary)
        base = kAccentLight;
    else if (highlighted && fill.getAlpha() > 0)
        base = base.brighter (0.07f);
    else if (down)
        base = base.darker (0.10f);

    if (base.getAlpha() > 0)
    {
        g.setColour (base);
        g.fillRoundedRectangle (b, corner);
    }
    if (border.getAlpha() > 0)
    {
        g.setColour (enabled ? border : kCardBorder.withMultipliedAlpha (0.6f));
        g.drawRoundedRectangle (b, corner, 1.0f);
    }
    if (enabled && glyph != Glyph::liveMuted && shouldDrawKeyboardFocusRing())
    {
        g.setColour (kAccentLight);
        g.drawRoundedRectangle (b.reduced (1.0f), corner - 1.0f, 1.0f);
    }
    const auto ink = enabled ? (on ? onTextColour : textColour) : kTextMuted.withMultipliedAlpha (0.6f);
    const auto font = uiFont (fontSize, bold, kerning);
    g.setColour (ink);
    if (glyph == Glyph::liveMuted)
    {
        g.setColour (fill);
        g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
        g.setColour (enabled ? border : kCardBorder.withMultipliedAlpha (0.6f));
        g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.0f);

        auto segments = b.reduced (2.0f);
        const int halfWidth = juce::roundToInt (segments.getWidth() * 0.5f);
        auto live = segments.removeFromLeft ((float) halfWidth);
        auto muted = segments;
        auto active = on ? muted : live;
        g.setColour (enabled ? onFill : kHover);
        g.fillRoundedRectangle (active, active.getHeight() * 0.5f);
        g.setFont (uiFont (fontSize, true));
        const auto drawState = [&] (juce::Rectangle<float> segment, const juce::String& label,
                                    bool selected, bool drawMuteSlash)
        {
            const auto stateInk = enabled
                ? (selected ? onTextColour : kTextSoft) : kTextMuted;
            const float labelWidth = juce::GlyphArrangement::getStringWidth (uiFont (fontSize, true), label);
            const float contentWidth = 8.0f + 4.0f + labelWidth;
            const float iconX = segment.getCentreX() - contentWidth * 0.5f;
            const float cy = segment.getCentreY();
            g.setColour (stateInk);
            g.drawRoundedRectangle (iconX + 1.0f, cy - 4.0f, 5.0f, 7.0f, 2.0f, 1.1f);
            g.drawLine (iconX + 0.4f, cy + 0.5f, iconX + 0.4f, cy + 2.2f, 1.1f);
            g.drawLine (iconX + 6.6f, cy + 0.5f, iconX + 6.6f, cy + 2.2f, 1.1f);
            g.drawLine (iconX + 0.4f, cy + 2.2f, iconX + 6.6f, cy + 2.2f, 1.1f);
            g.drawLine (iconX + 0.4f, cy + 3.8f, iconX + 6.6f, cy + 3.8f, 1.1f);
            if (drawMuteSlash)
                g.drawLine (iconX + 0.2f, cy - 5.0f, iconX + 7.0f, cy + 5.0f, 1.2f);
            g.drawText (label, juce::Rectangle<float> (iconX + 12.0f, segment.getY(),
                                                       labelWidth + 1.0f, segment.getHeight()),
                        juce::Justification::centredLeft, false);
        };
        drawState (live, "Live", ! on, false);
        drawState (muted, "Muted", on, true);
        if (enabled && shouldDrawKeyboardFocusRing())
        {
            g.setColour (kAccentLight);
            g.drawRoundedRectangle (b.reduced (1.0f), b.getHeight() * 0.5f - 1.0f, 1.0f);
        }
        return;
    }
    if (glyph == Glyph::liveBypass)
    {
        const float pw = 34.0f, ph = 18.0f;
        const auto area = getLocalBounds().toFloat();
        const auto pill = juce::Rectangle<float> (area.getX(), area.getCentreY() - ph * 0.5f, pw, ph);
        const auto trackFill = on ? kAccent : kTrack;
        g.setColour (enabled ? (down ? trackFill.darker (0.18f) : highlighted ? trackFill.brighter (0.13f) : trackFill)
                             : kTrack.withAlpha (0.6f));
        g.fillRoundedRectangle (pill, ph * 0.5f);
        const float thumbX = on ? pill.getRight() - 16.0f : pill.getX() + 2.0f;
        g.setColour (enabled ? (on ? juce::Colours::white : kTextSoft) : kTextMuted);
        g.fillEllipse (thumbX, pill.getY() + 2.0f, 14.0f, 14.0f);
        g.setColour (enabled ? kTextSoft : kTextMuted);
        drawCentredInk (g, uiFont (12.0f, false), getButtonText(),
                        juce::Rectangle<float> (pill.getRight() + 8.0f, area.getY(),
                                                area.getWidth() - pw - 8.0f, area.getHeight()),
                        juce::Justification::centredLeft);
        if (enabled && hasKeyboardFocus (false))
        {
            g.setColour (kAccentLight);
            g.drawRoundedRectangle (area.reduced (0.5f), 6.0f, 1.5f);
        }
        return;
    }
    if (glyph == Glyph::slotOne || glyph == Glyph::slotTwo)
    {
        const auto numberBox = juce::Rectangle<float> (b.getX() + 6.0f, b.getCentreY() - 8.0f,
                                                        16.0f, 16.0f);
        g.setColour (on ? kAmberBg : kInset);
        g.fillRoundedRectangle (numberBox, 4.0f);
        g.setColour (on ? kAmberBorder : kCardBorder);
        g.drawRoundedRectangle (numberBox, 4.0f, 1.0f);
        g.setColour (ink);
        g.setFont (uiFont (9.0f, true));
        g.drawText (glyph == Glyph::slotOne ? "1" : "2", numberBox,
                    juce::Justification::centred, false);
        const auto textBounds = b.withTrimmedLeft (26.0f)
                                 .withTrimmedRight (textRightInset > 0.0f ? textRightInset : 5.0f);
        drawCentredInk (g, font, getButtonText(), textBounds, juce::Justification::centredLeft);
        return;
    }
    if (glyph == Glyph::close)
    {
        const auto centre = b.getCentre();
        constexpr float half = 4.5f;
        juce::Path cross;
        cross.startNewSubPath (centre.translated (-half, -half));
        cross.lineTo (centre.translated (half, half));
        cross.startNewSubPath (centre.translated (half, -half));
        cross.lineTo (centre.translated (-half, half));
        g.strokePath (cross, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));
        return;
    }
    if (glyph == Glyph::plus)
    {
        const auto centre = b.getCentre();
        constexpr float half = 4.5f;
        juce::Path cross;
        cross.startNewSubPath (centre.x - half, centre.y);
        cross.lineTo (centre.x + half, centre.y);
        cross.startNewSubPath (centre.x, centre.y - half);
        cross.lineTo (centre.x, centre.y + half);
        g.strokePath (cross, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));
        return;
    }
    if (glyph == Glyph::dropdown)
    {
        auto textBounds = b.reduced (8.0f, 0.0f);
        textBounds.setWidth (juce::jmax (0.0f, textBounds.getWidth() - textRightInset));
        drawCentredInk (g, font, getButtonText(), textBounds, juce::Justification::centredLeft);
        const float cx = b.getRight() - 13.0f;
        const float cy = b.getCentreY();
        juce::Path caret;
        caret.startNewSubPath (cx - 3.0f, cy - 1.5f);
        caret.lineTo (cx, cy + 1.5f);
        caret.lineTo (cx + 3.0f, cy - 1.5f);
        g.setColour (ink);
        g.strokePath (caret, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
        return;
    }
    if (glyph == Glyph::none)
    {
        auto textBounds = b.reduced (6.0f, 0.0f);
        textBounds.setWidth (juce::jmax (0.0f, textBounds.getWidth() - textRightInset));
        drawCentredInk (g, font, getButtonText(), textBounds);
        return;
    }

    const float textW = juce::GlyphArrangement::getStringWidth (font, getButtonText());
    const bool iconOnlySave = glyph == Glyph::save && getButtonText().isEmpty();
    const float iconW = glyph == Glyph::speaker ? 18.0f : (iconOnlySave ? 12.0f : 11.0f);
    const float gap = glyph == Glyph::speaker ? 8.0f : (iconOnlySave ? 0.0f : 6.0f);
    const float total = iconW + gap + textW;
    const float x0 = ((float) getWidth() - total) * 0.5f;
    const float cy = (float) getHeight() * 0.5f;
    if (glyph == Glyph::record)
    {
        g.fillEllipse (x0, cy - 4.0f, 8.0f, 8.0f);
    }
    else if (glyph == Glyph::play)
    {
        juce::Path tri;
        tri.addTriangle (x0 + 0.5f, cy - 5.0f, x0 + 0.5f, cy + 5.0f, x0 + 9.0f, cy);
        g.fillPath (tri);
    }
    else if (glyph == Glyph::stop)
    {
        g.fillRoundedRectangle (x0 + 0.5f, cy - 4.0f, 8.0f, 8.0f, 1.5f);
    }
    else if (glyph == Glyph::calibrate)
    {
        juce::Path pulse;
        pulse.startNewSubPath (x0 + 0.4f, cy);
        pulse.lineTo (x0 + 2.5f, cy);
        pulse.lineTo (x0 + 4.1f, cy - 4.2f);
        pulse.lineTo (x0 + 6.0f, cy + 4.0f);
        pulse.lineTo (x0 + 7.7f, cy - 1.7f);
        pulse.lineTo (x0 + 9.8f, cy - 1.7f);
        g.strokePath (pulse, juce::PathStrokeType (1.45f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));
    }
    else if (glyph == Glyph::signal)
    {
        g.drawLine (x0 + 1.5f, cy + 3.5f, x0 + 1.5f, cy - 3.5f, 1.5f);
        g.drawLine (x0 + 5.0f, cy + 5.0f, x0 + 5.0f, cy - 5.0f, 1.5f);
        g.drawLine (x0 + 8.5f, cy + 2.5f, x0 + 8.5f, cy - 2.5f, 1.5f);
    }
    else if (glyph == Glyph::keyboard)
    {
        g.drawRoundedRectangle (x0 + 0.5f, cy - 4.5f, 10.0f, 9.0f, 1.4f, 1.2f);
        for (int row = 0; row < 2; ++row)
            for (int col = 0; col < 3; ++col)
                g.fillRoundedRectangle (x0 + 2.0f + col * 2.8f, cy - 2.8f + row * 2.7f,
                                        1.6f, 1.2f, 0.3f);
    }
    else if (glyph == Glyph::info)
    {
        g.drawEllipse (x0 + 0.7f, cy - 4.5f, 9.0f, 9.0f, 1.2f);
        g.setFont (uiFont (8.5f, true));
        g.drawText ("i", juce::Rectangle<float> (x0 + 0.5f, cy - 5.2f, 9.4f, 10.4f),
                    juce::Justification::centred, false);
    }
    else if (glyph == Glyph::reset)
    {
        juce::Path arc;
        arc.addCentredArc (x0 + 5.5f, cy, 4.0f, 4.0f, 0.0f,
                           juce::MathConstants<float>::pi * 0.20f,
                           juce::MathConstants<float>::pi * 1.78f, true);
        g.strokePath (arc, juce::PathStrokeType (1.25f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
        juce::Path arrow;
        arrow.addTriangle (x0 + 1.0f, cy - 3.8f, x0 + 4.8f, cy - 4.8f, x0 + 3.4f, cy - 1.0f);
        g.fillPath (arrow);
    }
    else if (glyph == Glyph::save)
    {
        g.drawRoundedRectangle (x0 + 1.0f, cy - 5.0f, 9.0f, 10.0f, 1.0f, 1.2f);
        g.drawRoundedRectangle (x0 + 3.0f, cy - 4.2f, 5.0f, 3.2f, 0.6f, 0.9f);
        g.fillRoundedRectangle (x0 + 3.0f, cy + 1.0f, 5.0f, 3.0f, 0.6f);
    }
    else if (glyph == Glyph::loop)
    {
        juce::Path p;
        p.startNewSubPath (x0 + 1.0f, cy - 1.5f);
        p.lineTo (x0 + 1.0f, cy - 2.8f);
        p.quadraticTo (x0 + 1.0f, cy - 3.8f, x0 + 2.5f, cy - 3.8f);
        p.lineTo (x0 + 8.5f, cy - 3.8f);
        p.startNewSubPath (x0 + 6.8f, cy - 5.6f);
        p.lineTo (x0 + 9.0f, cy - 3.8f);
        p.lineTo (x0 + 6.8f, cy - 2.0f);
        p.startNewSubPath (x0 + 10.0f, cy + 1.5f);
        p.lineTo (x0 + 10.0f, cy + 2.8f);
        p.quadraticTo (x0 + 10.0f, cy + 3.8f, x0 + 8.5f, cy + 3.8f);
        p.lineTo (x0 + 2.5f, cy + 3.8f);
        p.startNewSubPath (x0 + 4.2f, cy + 2.0f);
        p.lineTo (x0 + 2.0f, cy + 3.8f);
        p.lineTo (x0 + 4.2f, cy + 5.6f);
        g.strokePath (p, juce::PathStrokeType (1.25f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
    }
    else if (glyph == Glyph::folder)
    {
        juce::Path p;
        p.startNewSubPath (x0 + 0.8f, cy - 3.6f);
        p.lineTo (x0 + 4.2f, cy - 3.6f);
        p.lineTo (x0 + 5.4f, cy - 2.2f);
        p.lineTo (x0 + 10.2f, cy - 2.2f);
        p.lineTo (x0 + 10.2f, cy + 4.2f);
        p.lineTo (x0 + 0.8f, cy + 4.2f);
        p.closeSubPath();
        g.strokePath (p, juce::PathStrokeType (1.25f, juce::PathStrokeType::mitered,
                                               juce::PathStrokeType::rounded));
    }
    else if (glyph == Glyph::download)
    {
        juce::Path p;
        p.startNewSubPath (x0 + 5.5f, cy - 4.8f);
        p.lineTo (x0 + 5.5f, cy + 1.8f);
        p.startNewSubPath (x0 + 3.0f, cy - 0.6f);
        p.lineTo (x0 + 5.5f, cy + 2.0f);
        p.lineTo (x0 + 8.0f, cy - 0.6f);
        p.startNewSubPath (x0 + 1.0f, cy + 1.8f);
        p.lineTo (x0 + 1.0f, cy + 4.6f);
        p.lineTo (x0 + 10.0f, cy + 4.6f);
        p.lineTo (x0 + 10.0f, cy + 1.8f);
        g.strokePath (p, juce::PathStrokeType (1.25f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
    }
    else if (glyph == Glyph::speaker)
    {
        const auto speakerInk = enabled && ! on ? kAccent : ink;
        g.setColour (speakerInk);
        juce::Path speaker;
        speaker.startNewSubPath (x0 + 1.5f, cy - 3.0f);
        speaker.lineTo (x0 + 5.0f, cy - 3.0f);
        speaker.lineTo (x0 + 9.5f, cy - 6.5f);
        speaker.lineTo (x0 + 9.5f, cy + 6.5f);
        speaker.lineTo (x0 + 5.0f, cy + 3.0f);
        speaker.lineTo (x0 + 1.5f, cy + 3.0f);
        speaker.closeSubPath();
        g.fillPath (speaker);

        if (on)
        {
            g.setColour (base);
            g.drawLine (x0 + 2.0f, cy - 7.0f, x0 + 15.0f, cy + 6.0f, 3.5f);
            g.setColour (speakerInk);
            g.drawLine (x0 + 2.0f, cy - 7.0f, x0 + 15.0f, cy + 6.0f, 1.5f);
        }
        else
        {
            juce::Path waves;
            waves.startNewSubPath (x0 + 12.0f, cy - 3.0f);
            waves.quadraticTo (x0 + 15.2f, cy, x0 + 12.0f, cy + 3.0f);
            waves.startNewSubPath (x0 + 14.2f, cy - 5.3f);
            waves.quadraticTo (x0 + 19.2f, cy, x0 + 14.2f, cy + 5.3f);
            g.strokePath (waves, juce::PathStrokeType (1.35f, juce::PathStrokeType::curved,
                                                      juce::PathStrokeType::rounded));
        }
        g.setColour (ink);
    }
    drawCentredInk (g, font, getButtonText(), { x0 + iconW + gap, 0.0f, textW + 2.0f, (float) getHeight() },
                    juce::Justification::centredLeft);
}

void ConsoleButton::mouseDown (const juce::MouseEvent& event)
{
    keyboardFocusRing = false;
    repaint();
    juce::TextButton::mouseDown (event);
}

void ConsoleButton::mouseUp (const juce::MouseEvent& event)
{
    if (glyph == Glyph::liveMuted && isEnabled() && event.mouseWasClicked())
        setToggleState (event.getPosition().x < getWidth() / 2, juce::dontSendNotification);
    juce::TextButton::mouseUp (event);
}

void ConsoleButton::focusGained (FocusChangeType cause)
{
    keyboardFocusRing = cause != focusChangedByMouseClick;
    juce::TextButton::focusGained (cause);
    repaint();
}

void ConsoleButton::focusLost (FocusChangeType cause)
{
    keyboardFocusRing = false;
    juce::TextButton::focusLost (cause);
    repaint();
}

bool ConsoleButton::keyPressed (const juce::KeyPress& key)
{
    keyboardFocusRing = true;
    repaint();
    return juce::TextButton::keyPressed (key);
}

void RouteStatusLabel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (kBg);
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (kCardBorder);
    g.drawRoundedRectangle (bounds, 6.0f, 1.0f);
    juce::Label::paint (g);
}

//==============================================================================
void CardComponent::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (kCard);
    g.fillRoundedRectangle (b, kCardRadius);
    g.setColour (kCardBorder);
    g.drawRoundedRectangle (b, kCardRadius, 1.0f);
}

DisclosureButton::DisclosureButton (const juce::String& title, const juce::String& summary)
    : juce::TextButton (title), collapsedSummary (summary)
{
    setClickingTogglesState (true);
    setWantsKeyboardFocus (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setDescription (summary);
}

void DisclosureButton::setCollapsedSummary (juce::String summary)
{
    if (collapsedSummary == summary) return;
    collapsedSummary = std::move (summary);
    setDescription (collapsedSummary);
    repaint();
}

void DisclosureButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto box = getLocalBounds().toFloat().reduced (0.5f);
    const bool expanded = getToggleState();
    const bool focused = hasKeyboardFocus (false);
    g.setColour (down ? kInset : (highlighted || expanded ? kControl : kCard));
    g.fillRoundedRectangle (box, kCardRadius);
    g.setColour (focused ? kAccent : kCardBorder);
    g.drawRoundedRectangle (box, kCardRadius, focused ? 1.5f : 1.0f);

    auto content = getLocalBounds().reduced (14, 0);
    const auto icon = content.removeFromLeft (20).toFloat().withSizeKeepingCentre (9.0f, 9.0f);
    juce::Path chevron;
    if (expanded)
    {
        chevron.startNewSubPath (icon.getX(), icon.getCentreY() - 2.0f);
        chevron.lineTo (icon.getCentreX(), icon.getCentreY() + 2.0f);
        chevron.lineTo (icon.getRight(), icon.getCentreY() - 2.0f);
    }
    else
    {
        chevron.startNewSubPath (icon.getCentreX() - 2.0f, icon.getY());
        chevron.lineTo (icon.getCentreX() + 2.0f, icon.getCentreY());
        chevron.lineTo (icon.getCentreX() - 2.0f, icon.getBottom());
    }
    g.setColour (expanded ? kAccentLight : kTextDim);
    g.strokePath (chevron, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
    g.setColour (kText);
    g.setFont (sectionFont());
    g.drawText (getButtonText().toUpperCase(), content.removeFromLeft (200),
                juce::Justification::centredLeft, false);
    if (! expanded)
    {
        g.setColour (kTextDim);
        g.setFont (capsFont (8.5f));
        g.drawFittedText (collapsedSummary, content, juce::Justification::centredRight, 1);
    }
}

//==============================================================================
void WaveformView::setResult (std::shared_ptr<const CalibrationResult> r)
{
    result = std::move (r);
    repaint();
}

void WaveformView::setGuided (const GuidedPrompt& p)
{
    guided = p;
    repaint();
}

void WaveformView::setFailureText (const juce::String& text)
{
    failureText = text;
    repaint();
}

namespace
{
struct ReferenceGraph
{
    juce::Rectangle<float> bounds;
    std::array<juce::Rectangle<int>, 3> labels;
    std::array<std::array<float, reference::bands>, 3> curves;
    float low = -12, high = 12;

    float y (float value) const
    {
        return bounds.getBottom() - bounds.getHeight() * (value - low) / (high - low);
    }
};

ReferenceGraph makeReferenceGraph (const WaveformView& view, TurdPolishAudioProcessor& proc,
                                   const ReferenceSettings& plot)
{
    ReferenceGraph graph;
    const auto inner = view.getLocalBounds().toFloat().reduced (8.0f, 10.0f);
    graph.bounds = inner.reduced (12, 16);
    graph.bounds.removeFromTop (14);
    auto legend = inner.toNearestInt().reduced (8, 0).removeFromTop (16);
    graph.labels[0] = legend.removeFromLeft (76);
    graph.labels[1] = legend.removeFromLeft (48);
    graph.labels[2] = legend.removeFromLeft (72);
    graph.curves = { plot.targetShape, plot.sourceShape,
                     predictReferenceEqShape (plot.sourceShape, proc.getDisplayedChainParams(), proc.getCurrentSampleRate()) };
    for (const auto& curve : graph.curves)
        for (float v : curve)
        {
            graph.low = std::min (graph.low, v - 2);
            graph.high = std::max (graph.high, v + 2);
        }
    return graph;
}
}

void WaveformView::mouseMove (const juce::MouseEvent& e)
{
    int next = -1;
    const auto plot = proc.getReferencePlot();
    if (referenceVisible && plot.hasPlot)
    {
        const auto graph = makeReferenceGraph (*this, proc, plot);
        for (int i = 0; i < 3; ++i)
            if (graph.labels[i].contains (e.getPosition())) next = i;
        if (next < 0 && graph.bounds.getWidth() > 0 && graph.bounds.contains (e.position))
        {
            const float position = juce::jlimit (0.0f, (float) (reference::bands - 1),
                (e.position.x - graph.bounds.getX()) / graph.bounds.getWidth() * (reference::bands - 1));
            const int a = (int) position, b = std::min (a + 1, reference::bands - 1);
            const float t = position - a;
            float distance = 14.0f;
            for (int i = 0; i < 3; ++i)
            {
                const float v = graph.curves[i][a] + t * (graph.curves[i][b] - graph.curves[i][a]);
                const float d = std::abs (e.position.y - graph.y (v));
                if (d < distance) { distance = d; next = i; }
            }
        }
    }
    if (next != hoveredCurve) { hoveredCurve = next; repaint(); }
}

void WaveformView::mouseExit (const juce::MouseEvent&)
{
    if (hoveredCurve != -1) { hoveredCurve = -1; repaint(); }
}

void WaveformView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    g.setColour (kInset);
    g.fillRoundedRectangle (bounds, 8.0f);

    const auto inner = bounds.reduced (8.0f, 10.0f);
    const float centreY = inner.getCentreY();
    const float ampH = inner.getHeight() * 0.44f;

    // grid clipped to the rounded frame
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (bounds.reduced (1.0f), 8.0f);
        g.reduceClipRegion (clip);

        g.setColour (kInset);
        for (int i = 1; i < 12; ++i)
        {
            const float x = bounds.getX() + bounds.getWidth() * (float) i / 12.0f;
            g.drawVerticalLine ((int) x, bounds.getY(), bounds.getBottom());
        }
        for (int i = 1; i < 6; ++i)
        {
            const float y = bounds.getY() + bounds.getHeight() * (float) i / 6.0f;
            g.drawHorizontalLine ((int) y, bounds.getX(), bounds.getRight());
        }
        g.setColour (kInsetBorder);
        g.drawHorizontalLine ((int) centreY, bounds.getX(), bounds.getRight());
    }

    g.setColour (kInsetBorder);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 8.0f, 1.0f);

    auto drawFlatLine = [&]
    {
        g.setColour (kTextMuted);
        for (float x = inner.getX(); x < inner.getRight(); x += 7.0f)
            g.fillRect (x, centreY - 0.75f, 3.0f, 1.5f);
    };

    if (guided.stage != GuidedPrompt::off)
    {
        if (guided.stage == GuidedPrompt::loudChoice)
        {
            // Prompt sits above the Retake / Capture / Skip buttons along the bottom edge.
            const auto textArea = inner.toNearestInt().withTrimmedBottom (42);
            g.setFont (uiFont (13.5f, true));
            g.setColour (kText);
            g.drawText ("Loud take (optional)", textArea.withHeight (22), juce::Justification::centredTop, false);
            g.setFont (uiFont (11.5f));
            g.setColour (kTextDim);
            g.drawFittedText ("Shout, cheer or laugh for 5 s at the same distance as the speech take. "
                              "Used only to fit the compressor and limiter.",
                              textArea.withTrimmedTop (22).withHeight (34), juce::Justification::centredTop, 2);
            if (failureText.isNotEmpty())
            {
                g.setFont (uiFont (11.5f, true));
                g.setColour (kAmber);
                g.drawFittedText (failureText, textArea.withTrimmedTop (53), juce::Justification::centredTop, 2);
            }
            return;
        }

        if (guided.stage == GuidedPrompt::analyzing)
        {
            const auto pill = juce::Rectangle<float> (bounds.getX() + 12.0f, bounds.getY() + 10.0f, 112.0f, 22.0f);
            g.setColour (kAmberBg);
            g.fillRoundedRectangle (pill, 5.0f);
            g.setColour (kAmberBorder);
            g.drawRoundedRectangle (pill, 5.0f, 1.0f);
            g.setColour (kAmber);
            g.fillEllipse (pill.getX() + 9.0f, pill.getCentreY() - 3.0f, 6.0f, 6.0f);
            g.setFont (capsFont (9.5f));
            g.drawText ("ANALYZING", (int) pill.getX() + 21, (int) pill.getY(), 88, (int) pill.getHeight(),
                        juce::Justification::centredLeft, 1);
            g.setColour (kTextDim);
            g.setFont (uiFont (12.0f));
            g.drawText ("Measuring takes and rendering the session...", inner.toNearestInt(),
                        juce::Justification::centred, false);
            return;
        }

        // Guided capture: live waveform of the take in progress.
        const int buckets = std::max (40, (int) inner.getWidth() / 3);
        auto live = proc.getLiveWaveformMinMax (buckets);
        g.setColour (kAccent);
        for (int b = 0; b < buckets; ++b)
        {
            const float x = inner.getX() + ((float) b + 0.5f) * inner.getWidth() / (float) buckets;
            const float mn = live[(size_t) (b * 2)];
            const float mx = live[(size_t) (b * 2 + 1)];
            if (mx > mn + 1.0e-5f)
                g.drawLine (x, centreY - mx * ampH, x, centreY - mn * ampH, 1.8f);
        }
        drawFlatLine();

        const juce::String tag = juce::String ("RECORDING") + kDot
            + (guided.stage == GuidedPrompt::noise ? "NOISE"
               : guided.stage == GuidedPrompt::speech ? "SPEECH" : "LOUD");
        const auto pillFont = capsFont (9.5f);
        const float pillW = textW (pillFont, tag) + 34.0f;
        const auto pill = juce::Rectangle<float> (bounds.getX() + 12.0f, bounds.getY() + 10.0f, pillW, 22.0f);
        g.setColour (kAmberBg);
        g.fillRoundedRectangle (pill, 5.0f);
        g.setColour (kAmberBorder);
        g.drawRoundedRectangle (pill, 5.0f, 1.0f);
        g.setColour (kAmber);
        g.fillEllipse (pill.getX() + 9.0f, pill.getCentreY() - 3.0f, 6.0f, 6.0f);
        g.setFont (pillFont);
        g.drawText (tag, (int) pill.getX() + 21, (int) pill.getY(), (int) pillW, (int) pill.getHeight(),
                    juce::Justification::centredLeft, false);

        const float elapsed = juce::jlimit (0.0f, 1.0f, guided.progress) * (float) std::max (1, guided.seconds);
        g.setFont (numFont (11.5f, false));
        g.setColour (kTextSoft);
        const bool speech = guided.stage == GuidedPrompt::speech;
        const auto timerText = speech ? juce::String (elapsed, 1) + " s"
            : juce::String (elapsed, 1) + " / " + juce::String (guided.seconds) + " s";
        g.drawText (timerText,
                    (int) (pill.getRight() + 10.0f), (int) pill.getY(), 120, (int) pill.getHeight(),
                    juce::Justification::centredLeft, false);

        if (! speech)
        {
            const auto bar = juce::Rectangle<float> (inner.getX(), bounds.getBottom() - 10.0f, inner.getWidth(), 3.0f);
            g.setColour (kTrack);
            g.fillRoundedRectangle (bar, 1.5f);
            g.setColour (kAccent);
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * juce::jlimit (0.0f, 1.0f, guided.progress)), 1.5f);
        }

        if (guided.progress <= 0.0f)
        {
            g.setColour (kTextDim);
            g.setFont (uiFont (12.0f));
            g.drawText ("Waiting for audio input...", (int) inner.getX(), (int) centreY - 9, (int) inner.getWidth(), 18,
                        juce::Justification::centred, false);
        }
        return;
    }

    if (activityVisible)
    {
        const auto history = proc.getActivityHistory();
        const float width = inner.getWidth() / (float) history.size();
        for (size_t i = 0; i < history.size(); ++i)
        {
            const float x = inner.getX() + (float) i * width;
            g.setColour (history[i] == 2 ? kAmber : history[i] == 1 ? kAccent : kTrack);
            const float h = history[i] == 2 ? inner.getHeight() * .85f : history[i] == 1 ? inner.getHeight() * .55f : 3.0f;
            g.fillRoundedRectangle (x, inner.getBottom() - h, std::max (1.0f, width - 1), h, 1.0f);
        }
        g.setColour (kTextSoft);
        g.setFont (uiFont (11.0f));
        g.drawText (juce::String ("30 s input activity") + kDot + "amber = clipping", inner.toNearestInt(), juce::Justification::topLeft, false);
        return;
    }
    const auto& plot = proc.getReferencePlot();
    if (referenceVisible && plot.hasPlot)
    {
        const auto graph = makeReferenceGraph (*this, proc, plot);
        g.setFont (uiFont (11.0f));
        const std::array<juce::Colour, 3> colours { kAmber, kTextDim, kAccent };
        const std::array<const char*, 3> names { "Reference", "Input", "After EQ" };
        for (int i = 0; i < 3; ++i)
        {
            g.setColour (colours[i].withMultipliedAlpha (hoveredCurve < 0 || hoveredCurve == i ? 1.0f : .45f));
            g.drawText (names[i], graph.labels[i], juce::Justification::centredLeft, false);
        }
        auto drawCurve = [&] (int index)
        {
            juce::Path path;
            for (int i = 0; i < reference::bands; ++i)
            {
                float x = graph.bounds.getX() + graph.bounds.getWidth() * (float) i / (reference::bands - 1);
                float y = graph.y (graph.curves[index][i]);
                if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
            }
            g.setColour (colours[index].withMultipliedAlpha (hoveredCurve < 0 || hoveredCurve == index ? 1.0f : .3f));
            g.strokePath (path, juce::PathStrokeType (hoveredCurve == index ? 3.2f : 1.8f));
        };
        for (int i : { 1, 0, 2 }) if (i != hoveredCurve) drawCurve (i);
        if (hoveredCurve >= 0) drawCurve (hoveredCurve);
        return;
    }

    if (failureText.isNotEmpty())
    {
        drawFlatLine();
        g.setColour (kAmber);
        g.setFont (uiFont (12.5f));
        g.drawFittedText (failureText, inner.toNearestInt().reduced (24, 12),
                          juce::Justification::centred, 2);
        return;
    }

    if (dynamicsVisible)
    {
        const auto params = proc.getDisplayedChainParams();
        const auto history = proc.getDynamicsHistory();
        const bool globalSelected = activeModule == moduleCount;
        const bool gateOn = ! compareBefore && params.gateEnabled
            && (activeModule == (int) Module::gate || globalSelected);
        const bool compOn = ! compareBefore && params.compEnabled
            && (activeModule == (int) Module::compressor || globalSelected);
        const bool deEssSelected = activeModule == (int) Module::deEsser;
        const juce::Colour gateColour = kAmber, compColour = kSignalBlue;
        auto graph = inner.reduced (0, 3);
        graph.removeFromTop (gateOn ? 43.0f : 24.0f);
        graph.removeFromLeft (42);
        graph.removeFromRight (10);
        graph.removeFromBottom (12);
        if (graph.getHeight() < 15) return;
        auto y = [&] (float db) { return graph.getBottom() - graph.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 80) / 80); };
        g.setFont (uiFont (10.0f));
        for (int db : { 0, -20, -40, -60, -80 })
        {
            const float py = y ((float) db);
            g.setColour (kTrack);
            g.drawHorizontalLine ((int) py, graph.getX(), graph.getRight());
            g.setColour (kTextDim);
            g.drawText (juce::String (db), (int) inner.getX(), (int) py - 7, 36, 14,
                        juce::Justification::centredRight, false);
        }
        const auto legendArea = inner.toNearestInt().reduced (3, 0);
        auto legend = legendArea.withHeight (20);
        auto label = [&] (const juce::String& text, int width, juce::Colour colour)
        {
            g.setColour (colour);
            g.drawText (text, legend.removeFromLeft (width), juce::Justification::centredLeft, false);
        };
        label ("Raw input peak", 122, kAccent);
        if (gateOn) label ("Gate detector", 126, gateColour);
        if (compOn)
        {
            label ("Compressor input", 110, compColour);
            label ("Threshold " + juce::String (params.compThresholdDb, 1) + " dB", 116, compColour);
            label ("Ratio " + juce::String (params.compRatio, 1) + ":1", 87, compColour);
            label (juce::String (proc.getCompGrDb(), 1) + " dB reduction", 108, compColour);
        }
        if (deEssSelected)
        {
            label ("Sibilance band " + juce::String (params.deessFreq, 0) + " Hz", 190, kSignalBlue);
            label ("Threshold " + juce::String (params.deessThresholdDb, 1) + " dB", 150, kSignalBlue);
            label (params.deessEnabled ? "Enabled" : "Disabled", 72, params.deessEnabled ? kStatusOk : kTextDim);
        }

        const float closeDb = params.gateThresholdDb - params.gateCloseOffsetDb;
        if (gateOn)
        {
            const char* gateStatus = "Closed";
            switch (proc.getGateState())
            {
                case SpeechGate::State::open:      gateStatus = "Open"; break;
                case SpeechGate::State::holding:   gateStatus = "Holding"; break;
                case SpeechGate::State::releasing: gateStatus = "Releasing"; break;
                case SpeechGate::State::bypassed:  gateStatus = "Bypassed"; break;
                case SpeechGate::State::closed:    break;
            }
            legend = legendArea.withTrimmedTop (20).withHeight (19);
            label (juce::String ("Gate ") + gateStatus + kDot
                   + juce::String (proc.getGateReductionDb(), 1) + " dB reduction", 245, gateColour);
            label ("Opens at " + juce::String (params.gateThresholdDb, 1) + " dB"
                   + (params.eqEnabled ? kDot + "HPF " + juce::String (params.hpfHz, 0) + " Hz" : juce::String()),
                   220, gateColour);
            label ("Closes below " + juce::String (closeDb, 1) + " dB", 170, kTextDim);
        }

        auto trace = [&] (int channel, juce::Colour colour)
        {
            juce::Path path;
            bool started = false;
            for (int i = 0; i < history.count; ++i)
            {
                const auto& f = history.frames[i];
                const float db = channel == 0 ? f.input : channel == 1 ? f.gate : f.compressor;
                if (! std::isfinite (db) || db <= -80) { started = false; continue; }
                const float x = graph.getRight() - graph.getWidth() * (history.count - 1 - i)
                                                    / (TurdPolishAudioProcessor::dynamicsHistorySize - 1);
                if (! started) { path.startNewSubPath (x, y (db)); started = true; }
                else path.lineTo (x, y (db));
            }
            g.setColour (colour.withAlpha (.9f));
            g.strokePath (path, juce::PathStrokeType (1.7f));
        };
        trace (0, kAccent);
        if (gateOn) trace (1, gateColour);
        if (compOn) trace (2, compColour);
        if (gateOn)
        {
            drawDashedLine (g, graph.getX(), graph.getRight(), y (params.gateThresholdDb), 3, 4, 1.5f, gateColour);
            if (closeDb > -80.0f)
                drawDashedLine (g, graph.getX(), graph.getRight(), y (closeDb), 2, 5, 1.0f, gateColour.withAlpha (0.50f));
        }
        if (compOn) drawDashedLine (g, graph.getX(), graph.getRight(), y (params.compThresholdDb), 3, 4, 1.5f, compColour);
        return;
    }

    if (result == nullptr || ! result->valid || result->waveMin.empty())
    {
        // Idle: show the live microphone so "is my input working?" is answerable at a glance.
        const int buckets = std::max (40, (int) inner.getWidth() / 3);
        const auto live = proc.getLiveInputWaveformMinMax (buckets);
        g.setColour (kAccent.withAlpha (0.9f));
        for (int b = 0; b < buckets; ++b)
        {
            const float x = inner.getX() + ((float) b + 0.5f) * inner.getWidth() / (float) buckets;
            const float mn = live[(size_t) (b * 2)];
            const float mx = live[(size_t) (b * 2 + 1)];
            if (mx > mn + 1.0e-5f)
                g.drawLine (x, centreY - mx * ampH, x, centreY - mn * ampH, 1.8f);
        }
        drawFlatLine();

        if (proc.isInputSilent())
        {
            g.setColour (kAmber);
            g.setFont (uiFont (12.0f, true));
            const auto hint = proc.supportsStandalone()
                ? "No input signal"
                : "No input signal. Check the microphone selected in your host.";
            g.drawFittedText (hint,
                              inner.toNearestInt().reduced (24, 8), juce::Justification::centred, 2);
        }
        else
        {
            g.setColour (kTextDim);
            g.setFont (uiFont (12.0f));
            g.drawText ("Live input" + juce::String::fromUTF8 (" \xE2\x80\x94 ")
                            + "Choose Set up mic for room noise and speech. The louder take is optional.",
                        inner.toNearestInt(), juce::Justification::centred, false);
        }
        return;
    }

    // captured waveform, rendered as striped bars from the 720-bucket envelope
    const int srcN = (int) result->waveMin.size();
    const int bars = juce::jlimit (40, 300, (int) (inner.getWidth() / 3.2f));
    const float step = inner.getWidth() / (float) bars;
    const float barW = std::max (1.4f, step * 0.64f);
    g.setColour (kAccent);
    for (int b = 0; b < bars; ++b)
    {
        const int s = (int) ((long long) b * srcN / bars);
        const int e = std::max (s + 1, (int) ((long long) (b + 1) * srcN / bars));
        float mn = 0.0f, mx = 0.0f;
        for (int i = s; i < e && i < srcN; ++i)
        {
            mn = std::min (mn, result->waveMin[(size_t) i]);
            mx = std::max (mx, result->waveMax[(size_t) i]);
        }
        const float x = inner.getX() + (float) b * step + (step - barW) * 0.5f;
        const float yTop = centreY - mx * ampH;
        const float yBot = centreY - mn * ampH;
        g.fillRect (x, yTop, barW, std::max (1.0f, yBot - yTop));
    }

}

//==============================================================================
AnalyzerCard::AnalyzerCard (TurdPolishAudioProcessor& p)
    : proc (p), wave (p)
{
    addAndMakeVisible (wave);

    auto setupToggle = [this] (ConsoleButton& b, const juce::String& text, juce::Colour accent, bool before)
    {
        b.setButtonText (text);
        b.fill = juce::Colour (0);
        b.onFill = accent;
        b.border = juce::Colour (0);
        b.textColour = kTextSoft;
        b.onTextColour = kDark;
        b.radius = 6.0f;
        b.fontSize = 12.0f;
        b.bold = true;
        b.kerning = 0.01f;
        b.onClick = [this, before]
        {
            setCompare (before);
            if (auto* param = proc.getAPVTS().getParameter (pid::compareDry))
                param->setValueNotifyingHost (before ? 1.0f : 0.0f);
        };
        addAndMakeVisible (b);
    };
    setupToggle (beforeBtn, "Before", kAmber, true);
    setupToggle (afterBtn, "After", kAccent, false);
    setCompare (false);

    curveButton.setButtonText ("Curve");
    curveButton.setClickingTogglesState (true);
    curveButton.setTooltip ("Show reference, input and live predicted EQ response after matching.");
    curveButton.onClick = [this]
    {
        const bool show = curveButton.getToggleState();
        dynamicsButton.setToggleState (! show, juce::dontSendNotification);
        activityButton.setToggleState (false, juce::dontSendNotification);
        wave.showActivity (false);
        wave.showDynamics (! show);
        wave.showReference (show);
    };
    addAndMakeVisible (curveButton);

    dynamicsButton.setButtonText ("Dynamics");
    dynamicsButton.setToggleState (true, juce::dontSendNotification);
    dynamicsButton.setTooltip ("Raw input does not drive the gate directly. Compare the amber detector trace "
                               "with the opening line and the dimmer closing line. Hold and release can keep "
                               "audio audible below threshold. Range sets the attenuation when fully closed.");
    dynamicsButton.onClick = [this]
    {
        activityButton.setToggleState (false, juce::dontSendNotification);
        wave.showActivity (false);
        if (dynamicsButton.getToggleState())
        {
            curveButton.setToggleState (false, juce::dontSendNotification);
            wave.showReference (false);
        }
        wave.showDynamics (dynamicsButton.getToggleState());
    };
    addAndMakeVisible (dynamicsButton);
    activityButton.setButtonText ("Activity");
    activityButton.setClickingTogglesState (true);
    activityButton.setTooltip ("Show 30 seconds of input activity. Amber marks clipping.");
    activityButton.onClick = [this]
    {
        const bool show = activityButton.getToggleState();
        curveButton.setToggleState (false, juce::dontSendNotification);
        dynamicsButton.setToggleState (! show, juce::dontSendNotification);
        wave.showReference (false);
        wave.showDynamics (! show);
        wave.showActivity (show);
    };
    addAndMakeVisible (activityButton);

    profileButton.setButtonText ("Profile");
    profileButton.setTooltip ("Load, save, or clear a reference match");
    profileButton.onClick = [this]
    {
        juce::PopupMenu menu;
        menu.setLookAndFeel (&getLookAndFeel());
        menu.addItem (1, "Load profile...");
        menu.addItem (2, "Save profile...", proc.exportReferenceProfile().isNotEmpty());
        menu.addItem (3, "Clear Reference Match", proc.hasReferenceMatch());
        auto safe = juce::Component::SafePointer<AnalyzerCard> (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&profileButton),
            [safe] (int choice)
            {
                if (safe == nullptr || choice == 0) return;
                if (choice == 3)
                {
                    safe->proc.clearReferenceMatch();
                    if (safe->onClearReferenceMatch) safe->onClearReferenceMatch();
                }
                else safe->chooseProfile (choice == 2);
            });
    };
    addAndMakeVisible (profileButton);
    amountSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    amountSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 66, 22);
    amountSlider.setWantsKeyboardFocus (true);
    amountSlider.setTextValueSuffix ("%");
    amountSlider.setTooltip ("Reference match amount. Zero restores the calibrated chain.");
    amountAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.getAPVTS(), pid::referenceAmount, amountSlider);
    addAndMakeVisible (amountSlider);
    matchButton.setButtonText ("Level match");
    matchButton.setWantsKeyboardFocus (true);
    matchButton.setTooltip (levelMatchHelp);
    matchAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        proc.getAPVTS(), pid::compareMatch, matchButton);
    addAndMakeVisible (matchButton);
    beforeBtn.setVisible (false);
    afterBtn.setVisible (false);
    matchButton.setVisible (false);

    auto setupGuided = [this] (ConsoleButton& b, const juce::String& text, juce::Colour fill,
                               juce::Colour textCol, juce::Colour borderCol, int action)
    {
        b.setButtonText (text);
        b.fill = fill;
        b.onFill = fill;
        b.border = borderCol;
        b.textColour = textCol;
        b.onTextColour = textCol;
        b.radius = 8.0f;
        b.fontSize = 12.0f;
        b.bold = true;
        b.kerning = 0.01f;
        b.onClick = [this, action] { if (onGuidedAction != nullptr) onGuidedAction (action); };
        addAndMakeVisible (b);
        b.setVisible (false);
    };
    setupGuided (retakeNoiseButton, "Retake Noise", kControl, kText, kCardBorder, GuidedAction::retakeNoise);
    setupGuided (retakeSpeechButton, "Retake Speech", kControl, kText, kCardBorder, GuidedAction::retakeSpeech);
    setupGuided (loudButton, "Capture Loud", kAccent, kDark, juce::Colour (0), GuidedAction::captureLoud);
    setupGuided (skipLoudButton, "Skip Loud", kAmberBg, kAmber, kAmberBorder, GuidedAction::skipLoud);

}

void AnalyzerCard::chooseProfile (bool save)
{
    profileChooser = std::make_unique<juce::FileChooser> (
        save ? "Save reference profile" : "Load reference profile", juce::File(), "*.json");
    auto safe = juce::Component::SafePointer<AnalyzerCard> (this);
    const int chooserFlags = save ? (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting)
                           : (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles);
    profileChooser->launchAsync (chooserFlags, [safe, save] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr) return;
        auto file = chooser.getResult();
        if (file == juce::File()) return;
        if (save)
        {
            if (! file.hasFileExtension ("json")) file = file.withFileExtension ("json");
            if (! file.replaceWithText (safe->proc.exportReferenceProfile()))
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Profile", "Could not save profile.");
        }
        else
        {
            juce::String warning;
            const bool ok = safe->proc.importReferenceProfile (file.loadFileAsString(), warning);
            if (! ok || warning.isNotEmpty())
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Reference profile", warning);
        }
    });
}

void AnalyzerCard::resized()
{
    curveButton.setBounds (16, 15, 70, 28);
    profileButton.setBounds (92, 15, 64, 28);
    dynamicsButton.setBounds (162, 15, 102, 28);
    activityButton.setBounds (270, 15, 86, 28);
    amountSlider.setBounds (364, 15, std::max (80, getWidth() - 380), 28);

    constexpr int statsH = 48;
    wave.setBounds (16, 53, getWidth() - 32,
                    std::max (72, getHeight() - 53 - 12 - statsH - 8));

    // Guided loud-take choice buttons sit along the bottom of the waveform overlay.
    const auto wb = wave.getBounds();
    constexpr int gap = 8, count = 4, btnH = 30;
    const int bw = juce::jlimit (88, 130, (wb.getWidth() - 24 - gap * (count - 1)) / count);
    int bx = wb.getX() + (wb.getWidth() - (count * bw + gap * (count - 1))) / 2;
    const int by = wb.getBottom() - 12 - btnH;
    for (auto* b : { &retakeNoiseButton, &retakeSpeechButton, &loudButton, &skipLoudButton })
    {
        b->setBounds (bx, by, bw, btnH);
        bx += bw + gap;
    }

}

void AnalyzerCard::setResult (std::shared_ptr<const CalibrationResult> r)
{
    result = r;
    wave.setResult (std::move (r));
    repaint();
}

void AnalyzerCard::setFailureText (const juce::String& text)
{
    failureText = text;
    wave.setFailureText (text);
    repaint();
}

void AnalyzerCard::setGuided (const GuidedPrompt& p)
{
    guided = p;
    const bool choice = p.stage == GuidedPrompt::loudChoice;
    for (auto* b : { &retakeNoiseButton, &retakeSpeechButton, &loudButton, &skipLoudButton })
        if (b->isVisible() != choice)
            b->setVisible (choice);
    wave.setGuided (p);
    repaint();
}

void AnalyzerCard::setLoudButtonLabels (const juce::String& captureLabel, const juce::String& analyzeLabel)
{
    loudButton.setButtonText (captureLabel);
    skipLoudButton.setButtonText (analyzeLabel);
    // Keep the buttons packed from the left so a longer label never overflows the row.
    const auto wb = wave.getBounds();
    constexpr int gap = 8, btnH = 30;
    const int bw = juce::jlimit (88, 140, (wb.getWidth() - 24 - gap * 3) / 4);
    int bx = wb.getX() + (wb.getWidth() - (4 * bw + gap * 3)) / 2;
    const int by = wb.getBottom() - 12 - btnH;
    for (auto* b : { &retakeNoiseButton, &retakeSpeechButton, &loudButton, &skipLoudButton })
    {
        b->setBounds (bx, by, bw, btnH);
        bx += bw + gap;
    }
}

void AnalyzerCard::setCompare (bool before)
{
    beforeMode = before;
    wave.setCompareBefore (before);
    if (beforeBtn.getToggleState() != before)
        beforeBtn.setToggleState (before, juce::dontSendNotification);
    if (afterBtn.getToggleState() != ! before)
        afterBtn.setToggleState (! before, juce::dontSendNotification);
    repaint();
}

void AnalyzerCard::setCompareBefore (bool before) { setCompare (before); }

void AnalyzerCard::tickLive()
{
    if (guided.stage == GuidedPrompt::off
        && (wave.isDynamicsVisible() || wave.isActivityVisible() || result == nullptr || ! result->valid))
        wave.repaint();
}

void AnalyzerCard::paint (juce::Graphics& g)
{
    CardComponent::paint (g);
    const int w = getWidth(), h = getHeight();

    juce::String indText;
    juce::Colour indCol;
    if (guided.stage == GuidedPrompt::analyzing)
    {
        indText = "ANALYZING";
        indCol = kAmber;
    }
    else if (guided.stage == GuidedPrompt::loudChoice)
    {
        indText = "LOUD TAKE";
        indCol = kAmber;
    }
    else if (guided.stage != GuidedPrompt::off)
    {
        indText = guided.stage == GuidedPrompt::speech ? juce::String ("RECORDING")
            : "RECORDING " + juce::String ((int) std::round (guided.progress * 100.0f)) + "%";
        indCol = kAmber;
    }
    else if (beforeMode)
    {
        indText = "BYPASS PREVIEW";
        indCol = kAmber;
    }
    else
    {
        indText = "SIGNAL PREVIEW";
        indCol = kAccent;
    }
    {
        const auto indFont = capsFont (9.5f);
        const float tw = textW (indFont, indText);
        const float textX = (float) w - 16.0f - tw;
        g.setFont (indFont);
        g.setColour (indCol);
        g.drawText (indText, (int) textX, 41, (int) tw + 4, 12, juce::Justification::centredLeft, false);
        g.fillEllipse (textX - 12.0f, 44.0f, 5.0f, 5.0f);
    }

    constexpr int statsH = 48;
    const int statsTop = h - 12 - statsH;
    const int regionX = 16;
    const int regionR = w - 16;
    const int colW = std::max (70, (regionR - regionX) / 4);

    if (guided.stage != GuidedPrompt::off)
    {
        g.setFont (capsFont (9.5f));
        g.setColour (guided.stage == GuidedPrompt::loudChoice ? kAmber : kAccent);
        g.drawText (guided.step, regionX, statsTop, regionR - regionX, 14, juce::Justification::centredLeft, false);
        g.setFont (uiFont (11.5f));
        g.setColour (kTextSoft);
        g.drawFittedText (guided.message, regionX, statsTop + 16, regionR - regionX, 38,
                          juce::Justification::topLeft, 2);
    }
    else if (result != nullptr && result->valid && result->hasMeasuredLevels)
    {
        const auto* amount = proc.getAPVTS().getRawParameterValue (pid::referenceAmount);
        const bool refActive = proc.hasReferenceMatch()
            && proc.getAPVTS().getRawParameterValue (pid::referenceBypass)->load() < 0.5f;
        const juce::String refText = proc.hasReferenceMatch()
            ? juce::String (amount != nullptr ? amount->load() : 0.0f, 0) + "%" + kDot + (refActive ? "Active" : "Bypassed")
            : "Not set";
        struct Stat { const char* label; juce::String value; };
        const Stat stats[4] = {
            { "NOISE FLOOR", juce::String (result->noiseFloorDb, 1) + " dBFS" },
            { "SPEECH LEVEL", juce::String (result->speechLevelDb, 1) + " dBFS" },
            { "CALIBRATION SNR", juce::String (result->snrDb, 1) + " dB" },
            { "REFERENCE MATCH", refText }
        };

        const auto lblFont = capsFont (9.5f);
        const auto valFont = numFont (11.5f, false);
        for (int i = 0; i < 4; ++i)
        {
            const int x = regionX + i * colW;
            g.setFont (lblFont);
            g.setColour (kTextDim);
            g.drawText (stats[i].label, x, statsTop, colW - 12, 14, juce::Justification::centredLeft, false);
            g.setFont (valFont);
            g.setColour (i == 3 && refActive ? kStatusOk : kText);
            g.drawFittedText (stats[i].value, x, statsTop + 16, colW - 12, 22,
                              juce::Justification::centredLeft, 1);

            if (i < 3)
            {
                g.setColour (kCardBorder);
                g.fillRect (x + colW - 12, statsTop + 4, 1, 34);
            }
        }
    }
    else
    {
        g.setFont (uiFont (12.0f));
        g.setColour (kTextDim);
        const auto hint = result != nullptr && result->valid
            ? "This saved calibration has no room noise or speech readings."
            : "Set up mic to measure room noise and speech.";
        g.drawText (hint, regionX, statsTop, regionR - regionX, statsH, juce::Justification::centredLeft);
    }

}

//==============================================================================
SessionBar::SessionBar (TurdPolishAudioProcessor& p)
    : proc (p)
{
    playButton.onClick = [this]
    {
        if (proc.isSessionPlaying())
        {
            proc.requestSessionStopPlayback();
            if (privatePreviewActive)
            {
                proc.setPrivateSessionPreviewEnabled (false);
                privatePreviewActive = false;
                privatePreviewStopAtMs = 0.0;
            }
        }
        else if (proc.hasSession())
        {
            const bool usePrivatePreview = proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
            if (! usePrivatePreview || proc.setPrivateSessionPreviewEnabled (true))
            {
                privatePreviewActive = usePrivatePreview;
                privatePreviewStopAtMs = 0.0;
                proc.requestSessionPlay();
            }
            else
            {
                statusText = "Could not open private preview. Check your playback device.";
                statusIsError = true;
                statusUntilMs = juce::Time::getMillisecondCounterHiRes() + 7000.0;
            }
        }
        refresh();
    };
    playButton.radius = 6.0f;
    playButton.fontSize = 12.5f;
    playButton.fill = kAccent;
    playButton.onFill = kAccent;
    playButton.textColour = kDark;
    playButton.onTextColour = kDark;
    playButton.setButtonText ("Play");
    playButton.setComponentID ("session-play");
    playButton.setTooltip ("Make a voice sample with Voice test or Set up mic before playback.");
    playButton.glyph = ConsoleButton::Glyph::play;
    playButton.setEnabled (false);
    addAndMakeVisible (playButton);

    quickTestButton.setButtonText ("Voice test");
    quickTestButton.setComponentID ("session-quick-mic-test");
    quickTestButton.fill = kControl;
    quickTestButton.border = kCardBorder;
    quickTestButton.textColour = kText;
    quickTestButton.onFill = kAccentFill;
    quickTestButton.onTextColour = kAccent;
    quickTestButton.radius = 6.0f;
    quickTestButton.fontSize = 11.5f;
    quickTestButton.setTooltip (proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone
        ? "Record up to five seconds for private Before/After playback. No calibration or WAV files are needed."
        : "Record up to five seconds for Before/After playback through the plugin output. No calibration or WAV files are needed.");
    quickTestButton.onClick = [this] { if (onQuickTest) onQuickTest(); };
    addAndMakeVisible (quickTestButton);

    loopButton.onClick = [this]
    {
        proc.setSessionLoop (! proc.isSessionLoop());
        refresh();
    };
    loopButton.radius = 6.0f;
    loopButton.fontSize = 11.5f;
    loopButton.fill = kControl;
    loopButton.onFill = kAccentFill;
    loopButton.border = kCardBorder;
    loopButton.textColour = kTextSoft;
    loopButton.onTextColour = kAccent;
    loopButton.glyph = ConsoleButton::Glyph::loop;
    loopButton.setButtonText ("Loop");
    addAndMakeVisible (loopButton);

    saveButton.onClick = [this]
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        if (proc.startSessionSave())
        {
            statusText = "Saving WAVs...";
            statusIsError = false;
            statusUntilMs = now + 60000.0; // replaced by the real result when the job finishes
        }
        else if (! proc.isSessionSaveRunning() && ! proc.hasPendingSessionSave())
        {
            statusText = proc.hasSession() ? "Could not start saving WAVs." : "No session to save yet.";
            statusIsError = true;
            statusUntilMs = now + 7000.0;
        }
        refresh();
    };
    saveButton.radius = 6.0f;
    saveButton.fontSize = 11.5f;
    saveButton.fill = kControl;
    saveButton.border = kCardBorder;
    saveButton.textColour = kText;
    saveButton.glyph = ConsoleButton::Glyph::download;
    saveButton.setButtonText ("Save WAVs");
    saveButton.setEnabled (false);
    addAndMakeVisible (saveButton);

    loadButton.setButtonText ("Load WAV");
    loadButton.setTooltip ("Load a saved raw mic WAV for A/B playback or Reference Match.");
    loadButton.fill = kControl;
    loadButton.border = kCardBorder;
    loadButton.radius = 6.0f;
    loadButton.fontSize = 11.5f;
    loadButton.glyph = ConsoleButton::Glyph::folder;
    loadButton.onClick = [this] { if (onLoadWav) onLoadWav(); };
    addAndMakeVisible (loadButton);

    auto setupCompare = [this] (ConsoleButton& button, const char* label, bool before)
    {
        button.setButtonText (label);
        button.setComponentID (before ? "session-before" : "session-after");
        button.fill = juce::Colours::transparentBlack;
        button.border = juce::Colours::transparentBlack;
        button.textColour = kTextSoft;
        button.onFill = kAccent;
        button.onTextColour = kDark;
        button.radius = 5.0f;
        button.fontSize = 11.0f;
        button.setTooltip (before ? "Hear the raw microphone signal." : "Hear the processed signal.");
        button.onClick = [this, before]
        {
            if (auto* param = proc.getAPVTS().getParameter (pid::compareDry))
            {
                param->beginChangeGesture();
                param->setValueNotifyingHost (before ? 1.0f : 0.0f);
                param->endChangeGesture();
            }
            refresh();
        };
        addAndMakeVisible (button);
    };
    setupCompare (beforeButton, "Before", true);
    setupCompare (afterButton, "After", false);
    levelMatchButton.setButtonText ("Level match");
    levelMatchButton.setComponentID ("session-level-match");
    levelMatchButton.setTooltip ("Match the levels of Before and After for a fair comparison.");
    matchAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        proc.getAPVTS(), pid::compareMatch, levelMatchButton);
    addAndMakeVisible (levelMatchButton);
    referenceBypassButton.setButtonText ("Bypass");
    referenceBypassButton.setComponentID ("session-reference-bypass");
    referenceBypassButton.setTooltip ("Bypass Reference Match and hear the calibrated chain.");
    referenceBypassButton.setWantsKeyboardFocus (true);
    referenceBypassAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        proc.getAPVTS(), pid::referenceBypass, referenceBypassButton);
    addChildComponent (referenceBypassButton);
    referenceSummaryButton.setButtonText ("Open");
    referenceSummaryButton.setComponentID ("session-reference-open");
    referenceSummaryButton.setTitle ("Open Reference Match settings");
    referenceSummaryButton.setTooltip ("Open Reference Match, live scope, and calibration analysis controls.");
    referenceSummaryButton.setWantsKeyboardFocus (true);
    referenceSummaryButton.fill = kControl;
    referenceSummaryButton.border = kCardBorder;
    referenceSummaryButton.textColour = kTextSoft;
    referenceSummaryButton.radius = 5.0f;
    referenceSummaryButton.fontSize = 9.0f;
    referenceSummaryButton.onClick = [this]
    {
        if (onReferenceSummaryClick) onReferenceSummaryClick();
    };
    addAndMakeVisible (referenceSummaryButton);

    const bool standalone = proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
    if (! standalone)
    {
        liveMonitorButton.setButtonText ("Live Monitor");
        liveMonitorButton.setWantsKeyboardFocus (true);
        liveMonitorButton.setTooltip ("When on, the live microphone feeds the plugin output. Turn off to mute live monitoring while auditioning a session or to avoid feedback.");
        monitorAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            proc.getAPVTS(), pid::monitorEnabled, liveMonitorButton);
        addAndMakeVisible (liveMonitorButton);
    }

    if (standalone)
    {
        localMonitorButton.setButtonText ("Local monitor");
        localMonitorButton.setWantsKeyboardFocus (true);
        localMonitorButton.setTooltip ("Send a copy to the Windows default playback device. Turning this off leaves the virtual microphone active. Use headphones to prevent feedback.");
        localMonitorButton.onClick = [this]
        {
            if (! proc.setLocalMonitorEnabled (localMonitorButton.getToggleState()))
                localMonitorButton.setToggleState (proc.isLocalMonitorEnabled(), juce::dontSendNotification);
        };
        localMonitorButton.setToggleState (proc.isLocalMonitorEnabled(), juce::dontSendNotification);
        addAndMakeVisible (localMonitorButton);
    }

    liveBypassButton.setButtonText ("Live bypass");
    liveBypassButton.setComponentID ("session-live-bypass");
    liveBypassButton.setClickingTogglesState (true);
    liveBypassButton.setTooltip ("Send unprocessed microphone audio to the output. This does not change Before/After session playback.");
    liveBypassButton.fill = juce::Colours::transparentBlack;
    liveBypassButton.onFill = juce::Colours::transparentBlack;
    liveBypassButton.border = juce::Colours::transparentBlack;
    liveBypassButton.textColour = kTextSoft;
    liveBypassButton.onTextColour = kTextSoft;
    liveBypassButton.radius = 6.0f;
    liveBypassButton.fontSize = 12.0f;
    liveBypassAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        proc.getAPVTS(), pid::liveBypass, liveBypassButton);
    addAndMakeVisible (liveBypassButton);
}

void SessionBar::mouseDown (const juce::MouseEvent& e)
{
    const int statsTop = getHeight() - 40;
    const int lastCellStart = 16 + 3 * ((getWidth() - 47) / 4 + 5);
    if (e.y >= statsTop && e.x >= lastCellStart && onReferenceSummaryClick)
        onReferenceSummaryClick();
}

juce::Rectangle<int> SessionBar::waveBounds() const
{
    return getLocalBounds().withTrimmedLeft (14).withTrimmedRight (14)
                           .withTrimmedTop (65).withHeight (104);
}

void SessionBar::resized()
{
    constexpr int y = 34, h = 28, gap = 6;
    int x = 16;
    playButton.setBounds (x, y, 72, h); x += 72 + gap;
    loopButton.setBounds (x, y, 64, h); x += 64 + gap;
    beforeButton.setBounds (x, y + 1, 56, h - 2); x += 56 + 2;
    afterButton.setBounds (x, y + 1, 56, h - 2); x += 56 + gap;
    levelMatchButton.setBounds (x, y, 92, h); x += 92 + gap;
    quickTestButton.setBounds (x, y, 78, h);

    const int right = getWidth() - 16;
    saveButton.setBounds (right - 92, y, 92, h);
    loadButton.setBounds (saveButton.getX() - gap - 90, y, 90, h);

    const int statsTop = getHeight() - metricCardHeight - 8;
    const int pad = 12, cellGap = 8;
    const int cellWidth = (getWidth() - pad * 2 - cellGap * 3) / 4;
    const int referenceCellX = pad + 3 * (cellWidth + cellGap);
    const bool hasReferenceMatch = proc.hasReferenceMatch();
    referenceSummaryButton.setBounds (referenceCellX + cellWidth - (hasReferenceMatch ? 136 : 52),
                                      statsTop + 7, 46, 22);
    referenceBypassButton.setBounds (referenceCellX + cellWidth - 84, statsTop + 7, 78, 22);

    if (! headerControlsAttached)
    {
        const bool standalone = proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
        const int monitorWidth = standalone ? 132 : 164;
        const int monitorX = getWidth() - 18 - monitorWidth;
        liveBypassButton.setBounds (monitorX - 8 - 92, y, 92, h);
        if (standalone)
            localMonitorButton.setBounds (monitorX, y - 2, monitorWidth, 30);
        else
            liveMonitorButton.setBounds (monitorX, y - 2, monitorWidth, 30);
    }
}

juce::Rectangle<int> SessionBar::metricCardBounds (int index) const
{
    if (! juce::isPositiveAndBelow (index, 4)) return {};
    constexpr int pad = 12, cellGap = 8;
    const int cellWidth = (getWidth() - pad * 2 - cellGap * 3) / 4;
    return { pad + index * (cellWidth + cellGap), getHeight() - metricCardHeight - 8,
             juce::jmax (0, cellWidth), metricCardHeight };
}

juce::Rectangle<int> SessionBar::metricLabelBounds (int index) const
{
    auto card = metricCardBounds (index);
    if (card.isEmpty()) return {};
    const int reservedRight = index == 3 ? (proc.hasReferenceMatch() ? 140 : 56) : 2;
    return card.withTrimmedLeft (32).withTrimmedRight (reservedRight)
               .withY (card.getY() + 8).withHeight (13);
}

juce::Rectangle<int> SessionBar::metricValueBounds (int index) const
{
    auto card = metricCardBounds (index);
    if (card.isEmpty()) return {};
    const int reservedRight = index == 3 ? (proc.hasReferenceMatch() ? 140 : 56) : 2;
    return card.withTrimmedLeft (32).withTrimmedRight (reservedRight)
               .withY (card.getY() + 25).withHeight (13);
}

void SessionBar::attachHeaderControls (juce::Component& parent)
{
    if (headerControlsAttached)
        return;
    headerControlsAttached = true;
    getHeaderMonitorControl().setButtonText (proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone
        ? "Local" : "Live");
    getHeaderMonitorControl().setTitle (proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone
        ? "Local Monitor" : "Live Monitor");
    getHeaderMonitorControl().setTooltip (proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone
        ? "Local Monitor. Send a copy to the Windows default playback device. Use headphones to prevent feedback."
        : "Live Monitor. Feed the live microphone into the plugin output.");
    liveBypassButton.setButtonText ("Bypass");
    parent.addAndMakeVisible (getHeaderMonitorControl());
    parent.addAndMakeVisible (liveBypassButton);
    resized();
}

juce::ToggleButton& SessionBar::getHeaderMonitorControl()
{
    return proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone
        ? localMonitorButton : liveMonitorButton;
}

void SessionBar::markCalibrationSession()
{
    calibrationSession = proc.hasSession();
    calibrationSessionSourceGeneration = calibrationSession ? proc.getSessionSourceGeneration() : 0;
    repaint();
}

void SessionBar::updateButtons (bool playing, bool hasSession)
{
    const juce::String playText = playing ? juce::String ("Stop") : juce::String ("Play");
    if (playButton.getButtonText() != playText)
        playButton.setButtonText (playText);
    playButton.glyph = playing ? ConsoleButton::Glyph::stop : ConsoleButton::Glyph::play;
    const bool calBusy = proc.isCalRecording();
    const bool saveBusy = proc.isSessionSaveRunning();
    const bool playEnabled = (hasSession || playing) && ! calBusy;
    playButton.setEnabled (playEnabled);
    playButton.fill = playEnabled ? kAccent : kControl;
    playButton.textColour = playEnabled ? kDark : kTextMuted;
    playButton.setTooltip (playing ? "Stop session playback."
        : hasSession ? "Play the session for a Before/After comparison."
                     : "Make a voice sample with Voice test or Set up mic before playback.");
    const juce::String saveText = saveBusy ? juce::String ("Saving...") : juce::String ("Save WAVs");
    if (saveButton.getButtonText() != saveText)
        saveButton.setButtonText (saveText);
    saveButton.setEnabled (hasSession && ! calBusy && ! saveBusy);

    juce::String testText = "Voice test";
    if (quickTestState == QuickTestState::starting) testText = "Starting...";
    else if (quickTestState == QuickTestState::recording) testText = "Stop test";
    else if (quickTestState == QuickTestState::processing) testText = "Preparing...";
    if (quickTestButton.getButtonText() != testText)
        quickTestButton.setButtonText (testText);
    quickTestButton.setEnabled (quickTestState == QuickTestState::recording
                                || (quickTestState == QuickTestState::ready && quickTestEnabled && ! calBusy));
    quickTestButton.fill = quickTestState == QuickTestState::recording ? kAmberBg : kControl;
    quickTestButton.border = quickTestState == QuickTestState::recording ? kAmberBorder : kCardBorder;
    quickTestButton.textColour = quickTestState == QuickTestState::recording ? kAmber : kText;
    quickTestButton.repaint();

    const bool loop = proc.isSessionLoop();
    const bool before = proc.getAPVTS().getRawParameterValue (pid::compareDry)->load() > 0.5f;
    beforeButton.setToggleState (before, juce::dontSendNotification);
    afterButton.setToggleState (! before, juce::dontSendNotification);
    if (loopButton.getToggleState() != loop)
        loopButton.setToggleState (loop, juce::dontSendNotification);
    if (proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone
        && localMonitorButton.getToggleState() != proc.isLocalMonitorEnabled())
        localMonitorButton.setToggleState (proc.isLocalMonitorEnabled(), juce::dontSendNotification);
}

void SessionBar::setQuickTestState (QuickTestState state)
{
    if (quickTestState == state)
        return;
    quickTestState = state;
    refresh();
}

void SessionBar::setStatus (juce::String text, bool isError, double durationMs)
{
    statusText = std::move (text);
    statusIsError = isError;
    statusUntilMs = juce::Time::getMillisecondCounterHiRes() + durationMs;
    repaint();
}

void SessionBar::refresh()
{
    const double now = juce::Time::getMillisecondCounterHiRes();

    // WAV writing runs on a background thread; adopt its result here.
    if (! proc.isSessionSaveRunning() && proc.hasPendingSessionSave())
    {
        juce::String msg;
        bool ok = false;
        if (proc.collectSessionSaveResult (msg, ok))
        {
            statusText = msg;
            statusIsError = ! ok;
            statusUntilMs = now + 7000.0;
        }
    }

    const bool playing = proc.isSessionPlaying();
    if (privatePreviewActive)
    {
        if (playing || proc.isSessionPlayPending())
            privatePreviewStopAtMs = 0.0;
        else if (privatePreviewStopAtMs == 0.0)
            privatePreviewStopAtMs = now + 180.0;
        else if (now >= privatePreviewStopAtMs)
        {
            proc.setPrivateSessionPreviewEnabled (false);
            privatePreviewActive = false;
            privatePreviewStopAtMs = 0.0;
        }
    }
    const bool hasSession = proc.hasSession();
    const bool hasReferenceMatch = proc.hasReferenceMatch();
    if (referenceBypassButton.isVisible() != hasReferenceMatch)
    {
        referenceBypassButton.setVisible (hasReferenceMatch);
        resized();
    }
    const bool before = proc.getAPVTS().getRawParameterValue (pid::compareDry)->load() > 0.5f;
    const bool monitor = proc.getAPVTS().getRawParameterValue (pid::monitorEnabled)->load() > 0.5f;
    const bool loop = proc.isSessionLoop();
    const bool saving = proc.isSessionSaveRunning();

    const bool changed = playing != lastPlaying || hasSession != lastHasSession
                         || loop != lastLoop || before != lastBefore || monitor != lastMonitor
                         || saving != lastSaving;
    updateButtons (playing, hasSession);

    if (changed || playing || now < statusUntilMs)
        repaint();

    lastPlaying = playing;
    lastHasSession = hasSession;
    lastLoop = loop;
    lastBefore = before;
    lastMonitor = monitor;
    lastSaving = saving;
}

void SessionBar::paint (juce::Graphics& g)
{
    CardComponent::paint (g);
    const int w = getWidth();
    const double now = juce::Time::getMillisecondCounterHiRes();

    // Segmented Before/After container (#111317 track, 2 px inner padding).
    {
        const auto segment = beforeButton.getBounds().getUnion (afterButton.getBounds()).toFloat().expanded (2.0f, 2.0f);
        g.setColour (kInset);
        g.fillRoundedRectangle (segment, 6.0f);
        g.setColour (kCardBorder);
        g.drawRoundedRectangle (segment.reduced (0.5f), 6.0f, 1.0f);
    }

    g.setFont (sectionFont());
    const bool playing = proc.isSessionPlaying();
    const bool hasSession = proc.hasSession();
    if (calibrationSession && proc.getSessionSourceGeneration() != calibrationSessionSourceGeneration)
    {
        calibrationSession = false;
        calibrationSessionSourceGeneration = 0;
    }
    const bool before = proc.getAPVTS().getRawParameterValue (pid::compareDry)->load() > 0.5f;
    g.setColour (playing ? (before ? kAmber : kAccent) : kTextDim);
    g.drawText ("SESSION AUDITION", 16, 4, 240, 14,
                juce::Justification::centredLeft, false);
    const bool showTransient = statusText.isNotEmpty() && now < statusUntilMs;
    if (playing)
    {
        g.setFont (uiFont (10.5f, true));
        g.setColour (kTextSoft);
        g.drawText ("Session playback replaces the live scope",
                    juce::Rectangle<int> (w - 380, 3, 364, 16), juce::Justification::centredRight, false);
    }
    else if (showTransient)
    {
        g.setFont (uiFont (10.5f, true));
        g.setColour (statusIsError ? kStatusWarn : kTextSoft);
        g.drawFittedText (statusText, juce::Rectangle<int> (w - 380, 3, 364, 16),
                          juce::Justification::centredRight, 1);
    }
    else if (hasSession)
    {
        g.setFont (numFont (9.5f, false));
        g.setColour (kTextDim);
        const auto readyMsg = w >= 900
            ? "Session ready (" + formatSeconds (proc.getSessionDurationSeconds()) + " s)" + kDash
              + "Auditioning capture vs processed chain"
            : "Session ready" + kDot + formatSeconds (proc.getSessionDurationSeconds()) + " s";
        g.drawText (readyMsg, juce::Rectangle<int> (w - 420, 3, 404, 16), juce::Justification::centredRight, false);
    }

    const bool showSegmentLabels = hasSession && calibrationSession
        && proc.hasCalibrationTake (CalibrationTake::noise)
        && proc.hasCalibrationTake (CalibrationTake::speech);
    const auto wave = waveBounds().toFloat();
    g.setColour (kInset);
    g.fillRoundedRectangle (wave, 8.0f);

    // Keep the waveform inside the rounded inset
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (wave.reduced (1.0f), 8.0f);
        g.reduceClipRegion (clip);

        g.setColour (kCardBorder.withAlpha (0.45f));
        for (int i = 1; i < 6; ++i)
            g.drawVerticalLine ((int) (wave.getX() + wave.getWidth() * (float) i / 6.0f), wave.getY(), wave.getBottom());
        g.setColour (kInsetBorder);
        g.drawHorizontalLine ((int) wave.getCentreY(), wave.getX(), wave.getRight());

        const float signalTop = wave.getY() + (showSegmentLabels ? 16.0f : 0.0f);
        const float signalHeight = wave.getBottom() - signalTop;
        const float centreY = signalTop + signalHeight * 0.5f;
        const float ampH = signalHeight * 0.42f;
        const int bars = juce::jlimit (24, 240, (int) (wave.getWidth() / 2.4f));

        if (hasSession)
        {
            // Recompute the envelope only when the session buffers actually change; the
            // buffer can be up to 60 s and paint runs at 30 fps while playing.
            const int gen = proc.getSessionGeneration();
            if (gen != cachedWaveGen || bars != cachedWaveBars || before != cachedWaveBefore)
            {
                cachedWave = proc.getSessionWaveformMinMax (bars, false);
                cachedWaveGen = gen;
                cachedWaveBars = bars;
                cachedWaveBefore = before;
            }
        }

        const float duration = hasSession ? (float) proc.getSessionDurationSeconds() : 0.0f;
        const float position = hasSession ? proc.getSessionPositionSeconds() : 0.0f;
        const float progress = hasSession && duration > 0.0f ? juce::jlimit (0.0f, 1.0f, position / duration) : 0.0f;

        if (hasSession)
        {
            const auto params = proc.getDisplayedChainParams();
            if (params.gateEnabled)
            {
                const float gateAmp = juce::jlimit (0.04f, 0.36f, juce::Decibels::decibelsToGain (params.gateThresholdDb) * 2.5f);
                drawDashedLine (g, wave.getX(), wave.getRight(), centreY - gateAmp * ampH, 4.0f, 4.0f, 0.9f,
                                kAccent.withAlpha (0.28f));
                drawDashedLine (g, wave.getX(), wave.getRight(), centreY + gateAmp * ampH, 4.0f, 4.0f, 0.9f,
                                kAccent.withAlpha (0.28f));
            }

            g.setColour (kAccent.withAlpha (0.06f));
            g.fillRect (wave.getX(), wave.getY(), wave.getWidth() * progress, wave.getHeight());

            const float step = wave.getWidth() / (float) bars;
            const float barW = std::max (1.2f, step * 0.62f);
            for (int b = 0; b < bars && (size_t) (b * 2 + 1) < cachedWave.size(); ++b)
            {
                const float mn = cachedWave[(size_t) (b * 2)];
                const float mx = cachedWave[(size_t) (b * 2 + 1)];
                if (mx - mn < 1.0e-5f)
                    continue;
                const float x = wave.getX() + (float) b * step + (step - barW) * 0.5f;
                const bool played = ((float) b + 0.5f) / (float) bars <= progress;
                g.setColour (before ? kAmber.withAlpha (played ? 0.85f : 0.56f)
                                    : (played ? kText.withAlpha (0.86f) : kTextSoft.withAlpha (0.68f)));
                const float yTop = centreY - mx * ampH;
                const float yBot = centreY - mn * ampH;
                g.fillRect (x, yTop, barW, std::max (1.0f, yBot - yTop));
            }

            const float px = wave.getX() + wave.getWidth() * progress;
            g.setColour (kAccent.withAlpha (0.28f));
            g.fillRect (px - 3.0f, wave.getY(), 6.0f, wave.getHeight());
            g.setColour (kAccent.withAlpha (0.95f));
            g.fillRect (px - 1.0f, wave.getY(), 2.0f, wave.getHeight());
        }
        else
        {
            g.setColour (kTextDim);
            g.setFont (uiFont (10.5f, false));
            const juce::String hint = wave.getWidth() < 145.0f
                ? "No sample" : "No sample yet" + kDash + "Voice test or Set up mic.";
            g.drawText (hint,
                        (int) wave.getX(), (int) centreY - 7, (int) wave.getWidth(), 14,
                        juce::Justification::centred, false);
        }
    }
    g.setColour (kInsetBorder);
    g.drawRoundedRectangle (wave.reduced (0.5f), 8.0f, 1.0f);

    if (showSegmentLabels)
    {
        const double total = proc.getSessionDurationSeconds();
        const double noise = proc.getCalibrationTakeSeconds (CalibrationTake::noise);
        const double speech = proc.getCalibrationTakeSeconds (CalibrationTake::speech);
        const double loud = proc.hasCalibrationTake (CalibrationTake::loud)
            ? proc.getCalibrationTakeSeconds (CalibrationTake::loud) : 0.0;
        if (total > 0.0 && noise > 0.0 && speech > 0.0)
        {
            const auto waveArea = waveBounds().toFloat();
            const float noiseEnd = waveArea.getX() + waveArea.getWidth() * (float) (noise / total);
            const float speechEnd = waveArea.getX() + waveArea.getWidth() * (float) ((noise + speech) / total);
            g.setColour (kCardBorder);
            g.drawVerticalLine ((int) noiseEnd, waveArea.getY(), waveArea.getBottom());
            g.drawVerticalLine ((int) speechEnd, waveArea.getY(), waveArea.getBottom());
            auto timestamp = [] (double seconds)
            {
                const int total = juce::jmax (0, (int) std::floor (seconds));
                return juce::String (total / 60) + ":" + juce::String (total % 60).paddedLeft ('0', 2);
            };
            g.setFont (capsFont (8.0f));
            g.setColour (kTextSoft);
            g.drawFittedText (timestamp (0.0) + " ROOM NOISE (" + juce::String (noise, 1) + " s)",
                        juce::Rectangle<int> ((int) waveArea.getX() + 6, (int) waveArea.getY() + 2,
                            juce::jmax (40, (int) (noiseEnd - waveArea.getX()) - 8), 13),
                        juce::Justification::centredLeft, 1);
            g.drawFittedText (timestamp (noise) + " NORMAL SPEECH (" + juce::String (speech, 1) + " s)",
                        juce::Rectangle<int> ((int) noiseEnd + 6, (int) waveArea.getY() + 2,
                            juce::jmax (40, (int) (speechEnd - noiseEnd) - 8), 13),
                        juce::Justification::centredLeft, 1);
            if (loud > 0.0)
                g.drawFittedText (timestamp (noise + speech) + " LOUD TAKE (" + juce::String (loud, 1) + " s)",
                            juce::Rectangle<int> ((int) speechEnd + 6, (int) waveArea.getY() + 2,
                                juce::jmax (40, (int) (waveArea.getRight() - speechEnd) - 8), 13),
                            juce::Justification::centredLeft, 1);
        }
    }

    struct SummaryCell { juce::String label, value; juce::Colour valueColour; };
    const auto result = proc.getLatestResult();
    const bool hasMeasured = result != nullptr && result->valid && result->hasMeasuredLevels;
    juce::String referenceValue = "Not set";
    juce::Colour referenceColour = kTextSoft;
    if (proc.hasReferenceMatch())
    {
        const auto* amount = proc.getAPVTS().getRawParameterValue (pid::referenceAmount);
        const bool active = proc.getAPVTS().getRawParameterValue (pid::referenceBypass)->load() < 0.5f;
        referenceValue = juce::String (amount != nullptr ? amount->load() : 0.0f, 0) + "%" + kDot
                       + (active ? "Active" : "Bypassed");
        referenceColour = active ? kStatusOk : kTextSoft;
    }
    const auto noiseQual = [] (float db)
    { return db <= -55.0f ? "Clean room" : db <= -45.0f ? "Moderate" : "Noisy"; };
    const auto speechQual = [] (float db)
    { return db > -10.0f ? "Hot" : db >= -28.0f ? "Optimal" : "Quiet"; };
    const auto snrQual = [] (float db)
    { return db >= 30.0f ? "Excellent" : db >= 18.0f ? "Good" : "Low"; };
    const bool showQual = getWidth() >= 960;
    const SummaryCell cells[] = {
        { "CAPTURED NOISE", hasMeasured
            ? juce::String (result->noiseFloorDb, 1) + " dBFS"
              + (showQual ? kDash + noiseQual (result->noiseFloorDb) : juce::String())
            : proc.hasSavedCalibration() ? "Restored params" : "Not measured", kText },
        { "CAPTURED SPEECH", hasMeasured
            ? juce::String (result->speechLevelDb, 1) + " dBFS"
              + (showQual ? kDash + speechQual (result->speechLevelDb) : juce::String())
            : proc.hasSavedCalibration() ? "New takes needed" : "Not measured", kText },
        { "CALIBRATION SNR", hasMeasured
            ? juce::String (result->snrDb, 1) + " dB"
              + (showQual ? kDash + snrQual (result->snrDb) : juce::String())
            : proc.hasSavedCalibration() ? "Not available" : "After analysis", kText },
        { "REFERENCE MATCH", referenceValue, referenceColour }
    };
    const int statsTop = getHeight() - metricCardHeight - 8;
    constexpr int pad = 12, gap = 8;
    const int cellWidth = (getWidth() - pad * 2 - gap * 3) / 4;
    for (int i = 0; i < 4; ++i)
    {
        const auto cell = metricCardBounds (i);
        g.setColour (kControl);
        g.fillRoundedRectangle (cell.toFloat(), 6.0f);
        g.setColour (kCardBorder);
        g.drawRoundedRectangle (cell.toFloat().reduced (0.5f), 6.0f, 1.0f);

        const float cx = (float) cell.getX() + 16.0f;
        const float cy = (float) cell.getCentreY();
        const juce::PathStrokeType stroke (1.35f, juce::PathStrokeType::curved,
                                           juce::PathStrokeType::rounded);
        g.setColour (i == 3 ? cells[i].valueColour : kTextSoft);
        if (i == 0)
        {
            const float dxs[] { -6.0f, -3.0f, 0.0f, 3.0f, 6.0f };
            const float hs[] { 4.5f, 9.5f, 6.0f, 11.5f, 5.0f };
            constexpr float barW = 1.65f;
            for (int b = 0; b < 5; ++b)
                g.fillRoundedRectangle (cx + dxs[b] - barW * 0.5f, cy - hs[b] * 0.5f,
                                        barW, hs[b], barW * 0.5f);
        }
        else if (i == 1)
        {
            g.drawRoundedRectangle (cx - 2.6f, cy - 7.0f, 5.2f, 8.4f, 2.6f, 1.35f);
            juce::Path micStand;
            micStand.startNewSubPath (cx + 5.2f, cy - 2.2f);
            micStand.lineTo (cx + 5.2f, cy - 1.0f);
            micStand.addCentredArc (cx, cy - 1.0f, 5.2f, 5.0f, 0.0f,
                                    juce::MathConstants<float>::halfPi,
                                    juce::MathConstants<float>::pi * 1.5f, false);
            micStand.lineTo (cx - 5.2f, cy - 2.2f);
            micStand.startNewSubPath (cx, cy + 4.0f);
            micStand.lineTo (cx, cy + 6.8f);
            micStand.startNewSubPath (cx - 3.2f, cy + 6.8f);
            micStand.lineTo (cx + 3.2f, cy + 6.8f);
            g.strokePath (micStand, stroke);
        }
        else if (i == 2)
        {
            const float pivotY = cy + 2.4f;
            juce::Path gauge;
            gauge.addCentredArc (cx, pivotY, 6.2f, 6.2f, 0.0f,
                                 -juce::MathConstants<float>::halfPi,
                                 juce::MathConstants<float>::halfPi, true);
            gauge.startNewSubPath (cx, pivotY);
            gauge.lineTo (cx + 3.5f, pivotY - 4.2f);
            g.strokePath (gauge, stroke);
            g.fillEllipse (cx - 1.4f, pivotY - 1.4f, 2.8f, 2.8f);
        }
        else
        {
            g.drawEllipse (cx - 5.0f, cy - 5.0f, 10.0f, 10.0f, 1.35f);
            g.fillEllipse (cx - 1.5f, cy - 1.5f, 3.0f, 3.0f);
            juce::Path ticks;
            ticks.startNewSubPath (cx, cy - 7.0f); ticks.lineTo (cx, cy - 5.0f);
            ticks.startNewSubPath (cx, cy + 5.0f); ticks.lineTo (cx, cy + 7.0f);
            ticks.startNewSubPath (cx - 7.0f, cy); ticks.lineTo (cx - 5.0f, cy);
            ticks.startNewSubPath (cx + 5.0f, cy); ticks.lineTo (cx + 7.0f, cy);
            g.strokePath (ticks, stroke);
        }

        const auto labelArea = metricLabelBounds (i);
        const auto valueArea = metricValueBounds (i);
        g.setFont (capsFont (7.8f));
        g.setColour (kTextDim);
        g.drawFittedText (cells[i].label, labelArea,
                          juce::Justification::centredLeft, 1);
        g.setFont (numFont (9.2f, false));
        g.setColour (cells[i].valueColour);
        g.drawFittedText (cells[i].value, valueArea,
                          juce::Justification::centredLeft, 1);
    }
    if (playing)
    {
        g.setColour ((before ? kAmber : kAccent).withAlpha (0.85f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), kCardRadius, 1.6f);
    }
}

//==============================================================================
namespace
{
constexpr std::array<int, 4> overviewGroups { 0, 1, 3, 4 };
}

ChainOverview::ChainOverview (TurdPolishAudioProcessor& p) : proc (p)
{
    for (int i = 0; i < moduleCount; ++i)
    {
        auto& button = buttons[(size_t) i];
        button.setComponentID ("chain-overview-" + juce::String (i));
        button.setButtonText (moduleNames[(size_t) i]);
        button.fill = kControl;
        button.border = kCardBorder;
        button.textColour = kTextSoft;
        button.fontSize = 11.0f;
        button.setWantsKeyboardFocus (true);
        button.setTooltip ("Open " + juce::String (moduleNames[(size_t) i]) + " controls");
        button.onClick = [this, i] { if (onSelect) onSelect (i); };
        addChildComponent (button);
    }

    auto setupSimpleLabel = [this] (juce::Label& label, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (uiFont (10.5f, true));
        label.setColour (juce::Label::textColourId, kTextDim);
        label.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (label);
    };
    setupSimpleLabel (noiseCleanupLabel, "Noise reduction");
    setupSimpleLabel (speechClarityLabel, "Speech clarity");
    setupSimpleLabel (voiceLevelLabel, "Voice level");

    auto setupSimpleChoice = [this] (juce::ComboBox& choice, const juce::String& id,
                                     const juce::String& tooltip)
    {
        choice.setComponentID (id);
        choice.setWantsKeyboardFocus (true);
        choice.setTooltip (tooltip);
        choice.setColour (juce::ComboBox::backgroundColourId, kControl);
        choice.setColour (juce::ComboBox::outlineColourId, kCardBorder);
        choice.setColour (juce::ComboBox::textColourId, kTextSoft);
        choice.setColour (juce::ComboBox::arrowColourId, kTextDim);
        choice.addItem ("Off", 1);
        choice.addItem ("Light", 2);
        choice.addItem ("Strong", 3);
        choice.addItem ("Custom", 4);
        choice.setItemEnabled (4, false);
        addAndMakeVisible (choice);
    };
    setupSimpleChoice (noiseCleanupChoice, "simple-background-noise",
        "Set background-noise reduction to Off, Light, or Strong. Custom appears when Advanced controls use another amount.");
    setupSimpleChoice (speechClarityChoice, "simple-speech-clarity",
        "Add a gentle presence boost for intelligibility. Custom appears when Advanced controls use another amount.");
    noiseCleanupChoice.onChange = [this]
    {
        const int choice = noiseCleanupChoice.getSelectedId();
        const float strength = choice == 2 ? 0.50f : choice == 3 ? 0.80f : 0.0f;
        auto& apvts = proc.getAPVTS();
        if (choice == 2 || choice == 3)
            if (auto* amount = apvts.getParameter (pid::nrStrength))
            {
                amount->beginChangeGesture();
                amount->setValueNotifyingHost (amount->convertTo0to1 (strength));
                amount->endChangeGesture();
            }
        if (choice != 4)
            if (auto* enabledParam = apvts.getParameter (pid::nrEnabled))
            {
                enabledParam->beginChangeGesture();
                enabledParam->setValueNotifyingHost (enabledParam->convertTo0to1 (choice == 1 ? 0.0f : 1.0f));
                enabledParam->endChangeGesture();
            }
    };
    speechClarityChoice.onChange = [this]
    {
        const int choice = speechClarityChoice.getSelectedId();
        const float amountValue = choice == 2 ? 0.35f : choice == 3 ? 0.65f : 0.0f;
        auto& apvts = proc.getAPVTS();
        if (choice == 2 || choice == 3)
            if (auto* amount = apvts.getParameter (pid::clarityAmount))
            {
                amount->beginChangeGesture();
                amount->setValueNotifyingHost (amount->convertTo0to1 (amountValue));
                amount->endChangeGesture();
            }
        if (choice != 4)
            if (auto* enabledParam = apvts.getParameter (pid::clarityEnabled))
            {
                enabledParam->beginChangeGesture();
                enabledParam->setValueNotifyingHost (enabledParam->convertTo0to1 (choice == 1 ? 0.0f : 1.0f));
                enabledParam->endChangeGesture();
            }
    };

    voiceLevelSlider.setComponentID ("simple-voice-level");
    voiceLevelSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    voiceLevelSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 22);
    voiceLevelSlider.setRange (-12.0, 12.0, 0.1);
    voiceLevelSlider.setNumDecimalPlacesToDisplay (1);
    voiceLevelSlider.setTextValueSuffix (" dB");
    voiceLevelSlider.setTooltip ("Adjust the output level from 12 dB quieter to 12 dB louder.");
    voiceLevelSlider.setColour (juce::Slider::textBoxTextColourId, kTextSoft);
    voiceLevelSlider.setColour (juce::Slider::textBoxBackgroundColourId, kControl);
    voiceLevelSlider.setColour (juce::Slider::textBoxOutlineColourId, kCardBorder);
    voiceLevelSlider.setWantsKeyboardFocus (true);
    voiceLevelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.getAPVTS(), pid::outputGain, voiceLevelSlider);
    addAndMakeVisible (voiceLevelSlider);
    refresh();
}

void ChainOverview::refresh()
{
    const auto p = proc.getDisplayedChainParams();
    const auto nextOrder = resolveModuleOrder (p.modulePositions, p.chainOrder);
    bool changed = nextOrder != order;
    order = nextOrder;
    for (int i = 0; i < moduleCount; ++i)
    {
        const auto* value = proc.getAPVTS().getRawParameterValue (moduleEnabledId (i));
        const bool on = value != nullptr && value->load() > .5f;
        if (enabled[(size_t) i] != on) { enabled[(size_t) i] = on; changed = true; }
    }
    auto simpleChoiceFor = [] (bool isEnabled, float amount, float light, float strong)
    {
        if (! isEnabled) return 1;
        if (std::abs (amount - light) <= 0.005f) return 2;
        if (std::abs (amount - strong) <= 0.005f) return 3;
        return 4;
    };
    const auto& apvts = proc.getAPVTS();
    const auto* noiseOn = apvts.getRawParameterValue (pid::nrEnabled);
    const auto* noiseAmount = apvts.getRawParameterValue (pid::nrStrength);
    const auto* clarityOn = apvts.getRawParameterValue (pid::clarityEnabled);
    const auto* clarityAmount = apvts.getRawParameterValue (pid::clarityAmount);
    const int noiseChoice = noiseOn != nullptr && noiseAmount != nullptr
        ? simpleChoiceFor (noiseOn->load() > 0.5f, noiseAmount->load(), 0.50f, 0.80f) : 1;
    const int clarityChoice = clarityOn != nullptr && clarityAmount != nullptr
        ? simpleChoiceFor (clarityOn->load() > 0.5f, clarityAmount->load(), 0.35f, 0.65f) : 1;
    if (noiseCleanupChoice.getSelectedId() != noiseChoice)
        noiseCleanupChoice.setSelectedId (noiseChoice, juce::dontSendNotification);
    if (speechClarityChoice.getSelectedId() != clarityChoice)
        speechClarityChoice.setSelectedId (clarityChoice, juce::dontSendNotification);
    if (changed) { resized(); repaint(); }
}

void ChainOverview::resized()
{
    for (auto& button : buttons) button.setVisible (false);
    noiseCleanupLabel.setBounds (16, 6, 94, 24);
    noiseCleanupChoice.setBounds (112, 6, 86, 24);
    speechClarityLabel.setBounds (210, 6, 76, 24);
    speechClarityChoice.setBounds (288, 6, 84, 24);
    voiceLevelLabel.setBounds (384, 6, 70, 24);
    voiceLevelSlider.setBounds (456, 6, std::max (120, getWidth() - 472), 24);
    for (int row = 0; row < (int) overviewGroups.size(); ++row)
    {
        int x = 170;
        for (const int id : order)
        {
            if (moduleDisplayGroup (id) != row
                || (! enabled[(size_t) id] && id != (int) Module::limiter)) continue;
            auto& button = buttons[(size_t) id];
            const auto label = juce::String (moduleNames[(size_t) id])
                + (enabled[(size_t) id] ? "" : " (off)");
            button.setButtonText (label);
            const int width = label.length() * 8 + 22;
            button.setBounds (x, 37 + row * 22, width, 20);
            button.setVisible (true);
            x += width + 5;
        }
    }
}

void ChainOverview::paint (juce::Graphics& g)
{
    CardComponent::paint (g);
    g.setFont (groupFont());
    g.setColour (kTextDim);
    for (int row = 0; row < (int) overviewGroups.size(); ++row)
    {
        const int group = row;
        g.drawText (juce::String (moduleGroupNames[(size_t) group]).toUpperCase(), 16, 37 + row * 22, 148, 20,
                    juce::Justification::centredLeft, false);
        bool any = false;
        for (int id : order) if (moduleDisplayGroup (id) == group && enabled[(size_t) id]) any = true;
        if (! any && group != 3)
            g.drawText ("None added", 170, 37 + row * 22, 130, 20, juce::Justification::centredLeft, false);
    }
}

//==============================================================================
MeterCard::MeterCard (TurdPolishAudioProcessor& processor) : proc (processor)
{
    setInputGuidance (false, false);
}

void MeterCard::setActiveModule (int module)
{
    if (activeModule == module) return;
    activeModule = module;
    repaint();
}

void MeterCard::setInputGuidance (bool noLiveInput, bool standalone)
{
    auto guidance = juce::String ("Input and Output show peak levels in dBFS. Loudness shows integrated LUFS and estimated true peak in dBTP. ")
                  + "At 0 dBTP or higher, lower the output level to leave headroom. Click to reset loudness and peak hold. "
                  + "Peak Reduction sums the compressor, de-esser and limiter. See the gate's reduction in Dynamics.";
    if (noLiveInput)
    {
        guidance += standalone
            ? " No live input signal is being received. Check the selected microphone and mute state, then use Mic check."
            : " No live input signal is being received. Check the host's input selection and track routing.";
    }
    if (getTooltip() != guidance)
        setTooltip (guidance);
}

void MeterCard::setState (float inDbIn, float outDbIn, float grDbIn, float lufsIn, float tpIn)
{
    const float inC = juce::jlimit (-120.0f, 12.0f, inDbIn);
    const float outC = juce::jlimit (-120.0f, 12.0f, outDbIn);
    const float grC = juce::jmax (0.0f, grDbIn);
    if (std::abs (inC - inDb) < 0.05f && std::abs (outC - outDb) < 0.05f && std::abs (grC - grDb) < 0.05f
        && std::abs (lufsIn - lufs) < .05f && std::abs (tpIn - truePeak) < .05f)
        return;
    inDb = inC; outDb = outC; grDb = grC; lufs = lufsIn; truePeak = tpIn;
    repaint();
}

MeterCard::ScopeLabelBounds MeterCard::scopeLabelBoundsForAudit (int width, int height,
    float gateThresholdDb, float compThresholdDb, bool gateEnabled,
    bool compEnabled, bool deesserLabelVisible, float deesserFrequencyHz,
    bool liveSignalAvailable, bool sessionAudition)
{
    constexpr int padX = 14, padY = 8, splitGap = 12;
    const int metersWidth = juce::jlimit (340, width / 2, width * 48 / 100);
    const juce::Rectangle<float> scopeArea ((float) (padX + metersWidth + splitGap), (float) padY,
        (float) juce::jmax (120, width - padX - metersWidth - splitGap - padX),
        (float) juce::jmax (1, height - padY * 2));
    const auto font = numFont (10.5f, false);
    const auto gateText = gateEnabled
        ? (liveSignalAvailable ? "Gate Threshold: " : "Gate setting: ")
            + juce::String (gateThresholdDb, 1) + " dB" : juce::String();
    const auto compText = compEnabled
        ? (liveSignalAvailable ? "Comp Threshold: " : "Comp setting: ")
            + juce::String (compThresholdDb, 1) + " dB" : juce::String();
    const auto deesserText = deesserLabelVisible
        ? "De-Esser: " + juce::String (deesserFrequencyHz, 0) + " Hz" : juce::String();
    const auto stateText = ! deesserLabelVisible && ! liveSignalAvailable
        ? (sessionAudition ? juce::String ("SESSION AUDITION") : juce::String ("NO INPUT SIGNAL"))
        : juce::String();
    const auto yForDb = [&scopeArea] (float db)
    {
        return scopeArea.getBottom() - scopeArea.getHeight()
            * juce::jlimit (0.0f, 1.0f, (db + 80.0f) / 80.0f);
    };

    ScopeLabelBounds labels {};
    std::vector<juce::Rectangle<float>> placed;
    const float top = scopeArea.getY() + 2.0f;
    const float bottom = scopeArea.getBottom() - 16.0f;
    auto placeLabel = [&] (const juce::String& text, float x, float preferredY)
    {
        if (text.isEmpty()) return juce::Rectangle<float>();
        const float labelWidth = juce::jmin (juce::jmax (0.0f, scopeArea.getWidth() - 12.0f),
                                             std::ceil (textW (font, text)) + 16.0f);
        x = juce::jlimit (scopeArea.getX() + 6.0f,
                          scopeArea.getRight() - labelWidth - 6.0f, x);
        std::vector<float> candidates { juce::jlimit (top, bottom, preferredY) };
        for (float y = top; y <= bottom; y += 15.0f)
            candidates.push_back (y);
        if (candidates.empty() || std::abs (candidates.back() - bottom) > 0.1f)
            candidates.push_back (bottom);
        std::stable_sort (candidates.begin(), candidates.end(), [preferredY] (float a, float b)
        {
            return std::abs (a - preferredY) < std::abs (b - preferredY);
        });
        candidates.erase (std::unique (candidates.begin(), candidates.end(), [] (float a, float b)
        { return std::abs (a - b) < 0.1f; }), candidates.end());

        for (const float y : candidates)
        {
            const auto candidate = juce::Rectangle<float> (x, y, labelWidth, 14.0f);
            const bool collides = std::any_of (placed.begin(), placed.end(), [&candidate] (const auto& other)
            { return candidate.expanded (0.0f, 1.0f).intersects (other); });
            if (! collides)
            {
                placed.push_back (candidate);
                return candidate;
            }
        }

        const float fallbackY = juce::jlimit (top, bottom, top + (float) placed.size() * 15.0f);
        const auto fallback = juce::Rectangle<float> (x, fallbackY, labelWidth, 14.0f);
        placed.push_back (fallback);
        return fallback;
    };

    labels[2] = placeLabel (deesserText, scopeArea.getX() + 6.0f, scopeArea.getY() + 4.0f);
    float gatePreferredY = scopeArea.getY() + 2.0f;
    float compPreferredY = scopeArea.getY() + 2.0f;
    if (gateEnabled)
    {
        const float gateY = yForDb (gateThresholdDb);
        gatePreferredY = juce::jlimit (scopeArea.getY() + 2.0f, bottom,
            gateY > scopeArea.getY() + 18.0f ? gateY - 15.0f : gateY + 2.0f);
    }
    if (compEnabled)
    {
        const float compY = yForDb (compThresholdDb);
        compPreferredY = juce::jlimit (scopeArea.getY() + 2.0f, bottom,
            compY > scopeArea.getY() + 18.0f ? compY - 15.0f : compY + 2.0f);
    }
    const float compWidth = compText.isEmpty() ? 0.0f : std::ceil (textW (font, compText)) + 16.0f;
    const float gateX = scopeArea.getX() + 6.0f;
    const float compX = scopeArea.getRight() - compWidth - 6.0f;
    if (gateEnabled) labels[0] = placeLabel (gateText, gateX, gatePreferredY);
    if (compEnabled) labels[1] = placeLabel (compText, compX, compPreferredY);
    if (stateText.isNotEmpty())
    {
        const float stateWidth = std::ceil (textW (font, stateText)) + 16.0f;
        labels[3] = placeLabel (stateText, scopeArea.getCentreX() - stateWidth * 0.5f, bottom);
    }
    return labels;
}

void MeterCard::paint (juce::Graphics& g)
{
    CardComponent::paint (g);
    const int w = getWidth(), h = getHeight();
    constexpr int padX = 14, padY = 8;
    const int splitGap = 12;
    const int metersWidth = juce::jlimit (340, w / 2, w * 48 / 100);
    const auto metersArea = juce::Rectangle<int> (padX, padY, metersWidth, h - padY * 2);
    const auto scopeArea = juce::Rectangle<float> ((float) (metersArea.getRight() + splitGap), (float) padY,
        (float) juce::jmax (120, w - padX - metersArea.getRight() - splitGap), (float) (h - padY * 2));

    constexpr int colCount = 2, colGap = 10, rowGap = 6;
    const int colW = (metersArea.getWidth() - colGap * (colCount - 1)) / colCount;
    const int rowH = (metersArea.getHeight() - rowGap) / 2;
    const std::array<float, 5> dbfsTicks { -60.0f, -30.0f, -20.0f, -10.0f, 0.0f };

    auto drawSegmentedBar = [&] (juce::Rectangle<float> bar, float frac, bool peakOver)
    {
        g.setColour (kInset);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (kCardBorder);
        g.drawRoundedRectangle (bar.reduced (0.5f), 3.0f, 1.0f);
        if (frac <= 0.005f) return;
        const auto inner = bar.reduced (1.0f);
        const int maxSegs = juce::jmax (16, (int) (inner.getWidth() / 4.2f));
        const float segStep = inner.getWidth() / (float) maxSegs;
        const float segW = juce::jmax (1.6f, segStep - 1.3f);
        const int activeSegs = juce::jlimit (1, maxSegs, (int) std::round (frac * (float) maxSegs));
        for (int s = 0; s < activeSegs; ++s)
        {
            const float segmentDb = -60.0f + 60.0f * ((float) s + 0.5f) / (float) maxSegs;
            const auto zone = peakOver && s == maxSegs - 1 ? mfui::MeterZone::red
                                                          : mfui::dbfsMeterZone (segmentDb);
            g.setColour (mfui::meterZoneColour (zone));
            g.fillRoundedRectangle (inner.getX() + (float) s * segStep, inner.getY(), segW, inner.getHeight(), 1.0f);
        }
    };

    auto drawGainReductionBar = [&] (juce::Rectangle<float> bar, float grDb)
    {
        g.setColour (kInset);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (kCardBorder);
        g.drawRoundedRectangle (bar.reduced (0.5f), 3.0f, 1.0f);
        const auto inner = bar.reduced (1.0f);
        const int maxSegs = juce::jmax (16, (int) (inner.getWidth() / 4.2f));
        const float segStep = inner.getWidth() / (float) maxSegs;
        const float segW = juce::jmax (1.6f, segStep - 1.3f);
        const float frac = juce::jlimit (0.0f, 1.0f, grDb / 12.0f);
        const int activeSegs = grDb > 0.0f
            ? juce::jlimit (1, maxSegs, (int) std::round (frac * (float) maxSegs)) : 0;
        for (int s = 0; s < activeSegs; ++s)
        {
            const float segmentDb = 12.0f * ((float) s + 0.5f) / (float) maxSegs;
            auto zone = mfui::gainReductionMeterZone (segmentDb);
            if (grDb > 12.0f && s >= maxSegs - juce::jmax (1, maxSegs / 12))
                zone = mfui::MeterZone::red;
            g.setColour (mfui::meterZoneColour (zone));
            g.fillRoundedRectangle (inner.getX() + (float) s * segStep, inner.getY(), segW, inner.getHeight(), 1.0f);
        }
    };

    auto drawSolidBar = [&] (juce::Rectangle<float> bar, float frac, juce::Colour colour)
    {
        g.setColour (kInset);
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (kCardBorder);
        g.drawRoundedRectangle (bar.reduced (0.5f), 3.0f, 1.0f);
        if (frac <= 0.005f) return;
        const auto inner = bar.reduced (1.0f);
        g.setColour (colour);
        g.fillRoundedRectangle (inner.withWidth (juce::jmax (3.0f, inner.getWidth() * frac)), 2.5f);
    };

    auto drawDbfsTicks = [&] (juce::Rectangle<float> bar, bool isGr)
    {
        for (int ti = 0; ti < 5; ++ti)
        {
            const float tv = isGr ? (float) ti * 3.0f : dbfsTicks[(size_t) ti];
            const float tf = isGr ? tv / 12.0f : (tv + 60.0f) / 60.0f;
            const float tx = bar.getX() + 1.0f + (bar.getWidth() - 2.0f) * tf;
            g.setColour (kTextDim.withAlpha (0.55f));
            g.drawVerticalLine ((int) tx, bar.getY() - 1.0f, bar.getBottom() + 1.0f);
        }
    };

    // Always render the four meters in a stable 2x2 grid at every window width.
    for (int kind = 0; kind < 4; ++kind)
    {
        const int column = kind % 2;
        const int row = kind / 2;
        const int x = metersArea.getX() + column * (colW + colGap);
        const int y = metersArea.getY() + row * (rowH + rowGap) + 1;
        const auto bar = juce::Rectangle<float> ((float) x, (float) (y + 18), (float) colW, 6.0f);

        if (kind == 0 || kind == 2)
        {
            const bool isOut = kind == 2;
            const float val = isOut ? outDb : inDb;
            const float frac = juce::jlimit (0.0f, 1.0f, (val + 60.0f) / 60.0f);
            const bool clipped = val > -3.0f || (isOut && truePeak > 0.0f);
            g.setFont (capsFont (7.8f));
            g.setColour (kTextDim);
            g.drawText (isOut ? "OUTPUT" : "INPUT", x, y, colW / 2, 13, juce::Justification::centredLeft, false);
            g.setFont (numFont (9.5f, false));
            g.setColour (clipped ? kStatusWarn : kText);
            g.drawText (formatMeterDb (val), x, y, colW, 13, juce::Justification::centredRight, false);
            drawSegmentedBar (bar, frac, isOut && truePeak > 0.0f);
            drawDbfsTicks (bar, false);
        }
        else if (kind == 1)
        {
            const float gr = juce::jmax (0.0f, grDb);
            const float frac = juce::jlimit (0.0f, 1.0f, gr / 12.0f);
            g.setFont (capsFont (7.8f));
            g.setColour (kTextDim);
            g.drawText ("GAIN REDUCTION",
                        x, y, colW - 44, 13, juce::Justification::centredLeft, false);
            g.setFont (numFont (9.5f, false));
            g.setColour (kText);
            g.drawText ((gr > 0.05f ? "-" : "") + juce::String (gr, 1) + " dB",
                        x, y, colW, 13, juce::Justification::centredRight, false);
            drawGainReductionBar (bar, gr);
            drawDbfsTicks (bar, true);
        }
        else
        {
            const auto unavailable = juce::String::charToString (0x2014);
            const auto lufsText = lufs <= -90.0f ? unavailable : juce::String (lufs, 1);
            const auto peakText = truePeak <= -90.0f ? unavailable : juce::String (truePeak, 1);
            const auto readout = lufsText + " LUFS / " + peakText + " dBTP";
            const auto peakZone = mfui::truePeakMeterZone (truePeak);
            const bool hot = peakZone == mfui::MeterZone::amber;
            const bool clip = peakZone == mfui::MeterZone::red;
            const float lufsFrac = lufs <= -90.0f ? 0.0f : juce::jlimit (0.0f, 1.0f, (lufs + 48.0f) / 48.0f);
            const auto loudBar = bar.withTrimmedRight (18.0f);
            g.setFont (capsFont (7.8f));
            g.setColour (kTextDim);
            g.drawText ("LOUDNESS", x, y, 64, 13, juce::Justification::centredLeft, false);
            g.setFont (numFont (10.0f, false));
            g.setColour (mfui::meterZoneColour (peakZone));
            g.drawFittedText (readout, x + 64, y, colW - 64, 14, juce::Justification::centredRight, 1);
            drawSolidBar (loudBar, lufsFrac, clip ? kStatusWarn : kAccent);
            const float targetX = loudBar.getX() + 1.0f + (loudBar.getWidth() - 2.0f) * ((-16.0f + 48.0f) / 48.0f);
            g.setColour (kTextDim.withAlpha (0.75f));
            g.drawVerticalLine ((int) targetX, loudBar.getY() - 1.0f, loudBar.getBottom() + 1.0f);
            const float ledY = bar.getCentreY() - 2.5f;
            g.setColour (kStatusOk.withAlpha (! clip && ! hot ? 1.0f : 0.25f));
            g.fillEllipse ((float) x + (float) colW - 14.0f, ledY, 5.0f, 5.0f);
            g.setColour (clip ? kStatusWarn : hot ? kAccent : kStatusWarn.withAlpha (0.28f));
            g.fillEllipse ((float) x + (float) colW - 6.0f, ledY, 5.0f, 5.0f);
        }
    }

    // Divider between meters and dynamics scope.
    g.setColour (kCardBorder);
    g.fillRect (metersArea.getRight() + splitGap / 2, padY + 2, 1, h - padY * 2 - 4);

    // Side-by-side live dynamics scope showing simultaneous Gate & Comp thresholds.
    {
        g.setColour (kInset);
        g.fillRoundedRectangle (scopeArea, 8.0f);
        g.setColour (kCardBorder);
        g.drawRoundedRectangle (scopeArea.reduced (0.5f), 8.0f, 1.0f);

        juce::Graphics::ScopedSaveState save (g);
        juce::Path clip;
        clip.addRoundedRectangle (scopeArea.reduced (1.0f), 8.0f);
        g.reduceClipRegion (clip);

        auto yForDb = [&scopeArea] (float db)
        {
            return scopeArea.getBottom() - scopeArea.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 80.0f) / 80.0f);
        };
        g.setColour (kCardBorder.withAlpha (0.45f));
        for (int vi = 1; vi < 6; ++vi)
            g.drawVerticalLine ((int) (scopeArea.getX() + scopeArea.getWidth() * (float) vi / 6.0f),
                                scopeArea.getY(), scopeArea.getBottom());
        for (const float db : { -60.0f, -40.0f, -20.0f, 0.0f })
            g.drawHorizontalLine ((int) yForDb (db), scopeArea.getX() + 1.0f, scopeArea.getRight() - 1.0f);

        const auto params = proc.getDisplayedChainParams();
        const auto history = proc.getDynamicsHistory();
        auto drawTrace = [&] (int channel, juce::Colour colour, bool fillBelow)
        {
            juce::Path path, fill;
            bool started = false;
            float firstX = 0.0f, lastX = 0.0f;
            for (int i = 0; i < history.count; ++i)
            {
                const auto& frame = history.frames[i];
                const float db = channel == 0 ? frame.input : channel == 1 ? frame.gate : frame.compressor;
                if (! std::isfinite (db) || db <= -80.0f) { started = false; continue; }
                const float x = scopeArea.getRight() - scopeArea.getWidth() * (float) (history.count - 1 - i)
                    / (float) (TurdPolishAudioProcessor::dynamicsHistorySize - 1);
                const float y = yForDb (db);
                if (! started)
                {
                    path.startNewSubPath (x, y);
                    if (fillBelow) { fill.startNewSubPath (x, scopeArea.getBottom()); fill.lineTo (x, y); firstX = x; }
                    started = true;
                }
                else
                {
                    path.lineTo (x, y);
                    if (fillBelow) fill.lineTo (x, y);
                }
                lastX = x;
            }
            if (fillBelow && ! fill.isEmpty() && lastX > firstX)
            {
                fill.lineTo (lastX, scopeArea.getBottom());
                fill.closeSubPath();
                g.setColour (colour.withAlpha (0.12f));
                g.fillPath (fill);
            }
            g.setColour (colour.withAlpha (0.85f));
            g.strokePath (path, juce::PathStrokeType (1.3f));
        };

        const bool sessionAudition = proc.isSessionPlaying();
        const bool liveSignalAvailable = ! proc.isInputSilent() && ! sessionAudition;
        if (liveSignalAvailable)
        {
            drawTrace (0, kTextSoft, false);
            if (params.gateEnabled) drawTrace (1, kAccent, activeModule == (int) Module::gate);
            if (params.compEnabled) drawTrace (2, kSignalBlue, activeModule == (int) Module::compressor);
        }

        const auto labelFont = numFont (10.5f, false);
        const bool deesserLabelVisible = params.deessEnabled && activeModule == (int) Module::deEsser;
        const auto scopeLabels = scopeLabelBoundsForAudit (w, h, params.gateThresholdDb,
            params.compThresholdDb, params.gateEnabled, params.compEnabled,
            deesserLabelVisible, params.deessFreq, liveSignalAvailable, sessionAudition);
        g.setFont (labelFont);
        float gateY = -1000.0f;
        if (params.gateEnabled)
        {
            gateY = yForDb (params.gateThresholdDb);
            drawDashedLine (g, scopeArea.getX(), scopeArea.getRight(), gateY, 3.0f, 3.0f, 1.1f,
                            kAccent.withAlpha (liveSignalAvailable ? 0.70f : 0.38f));
            const auto gTxt = (liveSignalAvailable ? "Gate Threshold: " : "Gate setting: ")
                + juce::String (params.gateThresholdDb, 1) + " dB";
            const auto gPill = scopeLabels[0];
            g.setColour (kInset.withAlpha (0.86f));
            g.fillRoundedRectangle (gPill, 3.0f);
            g.setColour (liveSignalAvailable ? kAccent : kTextSoft);
            g.drawText (gTxt, gPill.toNearestInt(), juce::Justification::centred, false);
        }
        if (params.compEnabled)
        {
            const float compY = yForDb (params.compThresholdDb);
            drawDashedLine (g, scopeArea.getX(), scopeArea.getRight(), compY, 3.0f, 3.0f, 1.1f,
                            kSignalBlue.withAlpha (liveSignalAvailable ? 0.85f : 0.38f));
            const auto cTxt = (liveSignalAvailable ? "Comp Threshold: " : "Comp setting: ")
                + juce::String (params.compThresholdDb, 1) + " dB";
            const auto cPill = scopeLabels[1];
            g.setColour (kInset.withAlpha (0.86f));
            g.fillRoundedRectangle (cPill, 3.0f);
            g.setColour (liveSignalAvailable ? kSignalBlue : kTextSoft);
            g.drawText (cTxt, cPill.toNearestInt(), juce::Justification::centred, false);
        }
        if (deesserLabelVisible)
        {
            const auto dTxt = "De-Esser: " + juce::String (params.deessFreq, 0) + " Hz";
            const auto dPill = scopeLabels[2];
            g.setColour (kInset.withAlpha (0.88f));
            g.fillRoundedRectangle (dPill, 3.0f);
            g.setColour (kAmber);
            g.drawText (dTxt, dPill.toNearestInt(), juce::Justification::centred, false);
        }
        else if (sessionAudition)
        {
            g.setColour (kAmber);
            g.setFont (uiFont (11.5f, true));
            g.drawText ("SESSION AUDITION", scopeLabels[3].toNearestInt(),
                        juce::Justification::centred, false);
        }
        else if (! liveSignalAvailable)
        {
            g.setColour (kAmber);
            g.setFont (uiFont (12.0f, true));
            g.drawText ("NO INPUT SIGNAL", scopeLabels[3].toNearestInt(),
                        juce::Justification::centred, false);
        }
        else if (! params.gateEnabled && ! params.compEnabled)
        {
            g.setColour (kTextDim);
            g.drawText ("Live input", (int) scopeArea.getRight() - 80, (int) scopeArea.getY() + 4, 72, 14,
                        juce::Justification::centredRight, false);
        }
    }
}

//==============================================================================
ChainCard::ChainCard (TurdPolishAudioProcessor& p, bool effects)
    : proc (p), effectsOnly (effects)
{
    setWantsKeyboardFocus (true);
    setTitle (effectsOnly ? "Creative effects chain" : "Processing chain. Use arrow keys to select and reorder modules.");
    refreshEnabledStates();
    setTooltip (effectsOnly ? "Select an effect to edit it. Use the remove button or the arrows to reorder."
                            : "Select a processor to edit it. Drag a row or use arrow keys to reorder within its group.");
}

void ChainCard::setSelected (int index)
{
    if (selected != index)
    {
        selected = index;
        scrollSelectionIntoView();
        repaint();
    }
}

void ChainCard::refreshEnabledStates()
{
    bool changed = false;
    const auto p = proc.getDisplayedChainParams();
    const auto order = resolveModuleOrder (p.modulePositions, p.chainOrder);
    if (order != orderCache) { orderCache = order; changed = true; }
    for (int i = 0; i < moduleCount; ++i)
    {
        const auto* value = proc.getAPVTS().getRawParameterValue (moduleEnabledId (i));
        const bool on = value != nullptr && value->load() > .5f;
        if (enabledCache[(size_t) i] != on) { enabledCache[(size_t) i] = on; changed = true; }
    }
    if (changed) repaint();
}

int ChainCard::rowHeight() const
{
    return 32;
}

int ChainCard::getContentHeight() const noexcept
{
    int rows = effectsOnly ? 0 : moduleCount;
    if (effectsOnly)
        for (int id = 0; id < moduleCount; ++id)
            if (moduleDisplayGroup (id) == 2) ++rows;
    return (effectsOnly ? 40 + 24 : 4 * 24 + 24 + rowHeight()) + rows * rowHeight() + 8;
}

void ChainCard::scrollSelectionIntoView()
{
    auto* viewport = findParentComponentOfClass<juce::Viewport>();
    if (viewport == nullptr) return;
    const auto row = rowBounds (selected);
    if (row.isEmpty()) return;
    const int top = viewport->getViewPositionY();
    const int bottom = top + viewport->getHeight();
    if (row.getY() < top)
        viewport->setViewPosition (0, row.getY());
    else if (row.getBottom() > bottom)
        viewport->setViewPosition (0, row.getBottom() - viewport->getHeight());
}

bool ChainCard::groupVisible (int group) const
{
    return effectsOnly ? group == 2 : juce::isPositiveAndBelow (group, 4);
}

juce::Rectangle<int> ChainCard::rowBounds (int module) const
{
    int y = effectsOnly ? 40 : 0;
    const int h = rowHeight();
    for (int group = 0; group < 4; ++group)
    {
        if (! groupVisible (group)) continue;
        if (! effectsOnly) y += 24;
        for (int id : orderCache)
        {
            if (moduleDisplayGroup (id) != group) continue;
            if (id == module) return { 10, y, getWidth() - 20, h };
            y += h;
        }
    }
    if (! effectsOnly && module == moduleCount) return { 10, y + 24, getWidth() - 20, h };
    return {};
}

void ChainCard::setParameter (const char* id, float value)
{
    if (auto* p = proc.getAPVTS().getParameter (id))
    {
        const float normalized = p->convertTo0to1 (value);
        if (std::abs (p->getValue() - normalized) < .00001f) return;
        p->beginChangeGesture(); p->setValueNotifyingHost (normalized); p->endChangeGesture();
    }
}

void ChainCard::removeEffect (int module)
{
    if (! effectsOnly || module < 0 || module >= moduleCount || moduleGroup (module) != 3) return;
    setParameter (moduleEnabledId (module), 0);
    if (selected == module) selected = -1;
    refreshEnabledStates();
    repaint();
}

void ChainCard::moveModule (int module, int direction)
{
    if (module < 0 || module >= moduleCount || module == (int) Module::limiter) return;
    auto next = orderCache;
    int at = 0;
    while (at < moduleCount && next[(size_t) at] != module) ++at;
    for (int j = at + direction; j >= 0 && j < moduleCount; j += direction)
    {
        const int other = next[(size_t) j];
        if (moduleGroup (other) != moduleGroup (module)) break;
        if (! enabledCache[(size_t) other]) continue;
        std::swap (next[(size_t) at], next[(size_t) j]);
        setParameter (pid::chainOrder, 0);
        for (int pos = 0; pos < moduleCount; ++pos)
            setParameter (modulePositionIds[(size_t) next[(size_t) pos]], (float) pos);
        refreshEnabledStates();
        return;
    }
}

void ChainCard::showAddMenu()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    menu.addItem (100, "Open Global controls");
    menu.addItem (101, "Reset chain order");
    juce::Component::SafePointer<ChainCard> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int result)
    {
        if (safe == nullptr) return;
        if (result == 100)
        {
            if (safe->onSelect) safe->onSelect (moduleCount);
        }
        else if (result == 101)
        {
            safe->setParameter (pid::chainOrder, 0);
            for (int module = 0; module < moduleCount; ++module)
                safe->setParameter (modulePositionIds[(size_t) module], (float) defaultModulePositions[(size_t) module]);
            safe->refreshEnabledStates();
        }
    });
}

void ChainCard::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    dragModule = -1;
    if (effectsOnly && e.y < 38 && e.x >= getWidth() - 92) { showAddMenu(); return; }
    for (int id = 0; id <= moduleCount; ++id)
    {
        const auto r = rowBounds (id);
        if (r.isEmpty() || ! r.contains (e.getPosition())) continue;
        if (effectsOnly && e.x >= r.getRight() - 24)
        {
            removeEffect (id);
            return;
        }
        const int right = r.getRight() - (effectsOnly ? 24 : 0);
        if (effectsOnly && id < moduleCount && id != (int) Module::limiter && e.x >= right - 42)
        {
            moveModule (id, e.x < right - 21 ? -1 : 1);
            return;
        }
        setSelected (id);
        if (onSelect) onSelect (id);
        if (id < moduleCount && id != (int) Module::limiter
            && (effectsOnly ? e.x < right - 46 : true))
        {
            dragModule = id;
            dragOriginY = e.y;
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        }
        return;
    }
}

bool ChainCard::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress ('o', juce::ModifierKeys::noModifiers, 0))
    {
        showAddMenu();
        return true;
    }
    if (key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey)
    {
        if (onSelect) onSelect (selected);
        return true;
    }
    if (key == juce::KeyPress::leftKey || key == juce::KeyPress::rightKey)
    {
        if (selected < moduleCount)
            moveModule (selected, key == juce::KeyPress::leftKey ? -1 : 1);
        return true;
    }
    if (key != juce::KeyPress::upKey && key != juce::KeyPress::downKey
        && key != juce::KeyPress::homeKey && key != juce::KeyPress::endKey)
        return false;

    std::vector<int> visible;
    for (int group = 0; group < 4; ++group)
    {
        if (! groupVisible (group)) continue;
        for (int id : orderCache)
            if (moduleDisplayGroup (id) == group) visible.push_back (id);
    }
    if (! effectsOnly) visible.push_back (moduleCount);
    if (visible.empty()) return false;
    const auto current = std::find (visible.begin(), visible.end(), selected);
    int index = current == visible.end() ? 0 : (int) std::distance (visible.begin(), current);
    if (key == juce::KeyPress::homeKey) index = 0;
    else if (key == juce::KeyPress::endKey) index = (int) visible.size() - 1;
    else index = juce::jlimit (0, (int) visible.size() - 1,
                               index + (key == juce::KeyPress::upKey ? -1 : 1));
    setSelected (visible[(size_t) index]);
    if (onSelect) onSelect (selected);
    return true;
}

void ChainCard::mouseDrag (const juce::MouseEvent& e)
{
    if (dragModule < 0 || ! e.mouseWasDraggedSinceMouseDown()) return;
    const int delta = e.y - dragOriginY;
    if (std::abs (delta) < rowHeight() / 2) return;
    moveModule (dragModule, delta < 0 ? -1 : 1);
    dragOriginY = e.y;
}

void ChainCard::mouseUp (const juce::MouseEvent&)
{
    dragModule = -1;
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void ChainCard::paint (juce::Graphics& g)
{
    if (effectsOnly)
    {
        CardComponent::paint (g);
        g.setFont (sectionFont()); g.setColour (kTextDim);
        g.drawText ("CREATIVE", 15, 11, getWidth() - 92, 20,
                    juce::Justification::centredLeft, false);
        const auto add = juce::Rectangle<int> (getWidth() - 86, 8, 72, 24);
        g.setColour (kInset); g.fillRoundedRectangle (add.toFloat(), 6.0f);
        g.setColour (kCardBorder); g.drawRoundedRectangle (add.toFloat().reduced (0.5f), 6.0f, 1.0f);
        g.setColour (kTextSoft); g.setFont (uiFont (9.5f, true));
        g.drawText ("ORDER", add, juce::Justification::centred, false);
    }
    else
        g.fillAll (kCard);

    auto* railViewport = effectsOnly ? nullptr : findParentComponentOfClass<juce::Viewport>();
    const int viewTop = railViewport != nullptr ? railViewport->getViewPositionY() : 0;
    const int viewBottom = railViewport != nullptr ? viewTop + railViewport->getHeight() : getHeight();
    int y = effectsOnly ? 40 : 0;
    int sequence = 1;
    for (int group = 0; group < 4; ++group)
    {
        if (! groupVisible (group)) continue;
        if (! effectsOnly)
        {
            if (y >= viewTop && y + 24 <= viewBottom)
            {
                g.setColour (kCardBorder);
                g.fillRect (15, y + 1, getWidth() - 30, 1);
                g.setColour (kTextDim); g.setFont (groupFont());
                g.drawText (juce::String (moduleGroupNames[(size_t) group]).toUpperCase(),
                            16, y + 2, getWidth() - 32, 19,
                            juce::Justification::centredLeft, false);
            }
            y += 24;
        }
        for (int id : orderCache)
        {
            if (moduleDisplayGroup (id) != group) continue;
            const auto r = rowBounds (id);
            if (! effectsOnly && (r.getY() < viewTop || r.getBottom() > viewBottom))
            {
                y += rowHeight();
                ++sequence;
                continue;
            }
            const bool enabled = enabledCache[(size_t) id];
            if (selected == id)
            {
                g.setColour (kAccentFill); g.fillRoundedRectangle (r.toFloat(), 6.0f);
                g.setColour (kAmberBorder); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 6.0f, 1.0f);
            }
            if (hasKeyboardFocus (false) && selected == id)
            {
                g.setColour (kAccentLight);
                g.drawRoundedRectangle (r.toFloat().expanded (1.0f), 6.0f, 1.4f);
            }

            const float ledD = 7.0f;
            int textLeft = r.getX() + 23;
            int textRight = r.getRight() - (effectsOnly ? 26 : 8);
            if (effectsOnly)
            {
                g.setColour (enabled ? kAccent : juce::Colour (0xFF4A5160));
                g.fillEllipse ((float) r.getX() + 10.0f, (float) r.getCentreY() - ledD * 0.5f, ledD, ledD);
            }
            else
            {
                g.setColour (selected == id ? kTextSoft : kTextDim);
                g.setFont (numFont (9.5f, false));
                g.drawText (juce::String (sequence).paddedLeft ('0', 2), r.getX() + 8, r.getY(), 20,
                            r.getHeight(), juce::Justification::centredLeft, false);
                textLeft = r.getX() + 32;
                const float ledX = (float) r.getRight() - 11.0f;
                if (enabled)
                {
                    g.setColour (kAccent);
                    g.fillEllipse (ledX - ledD * 0.5f, (float) r.getCentreY() - ledD * 0.5f, ledD, ledD);
                }
                else
                {
                    g.setColour (kTextDim);
                    g.drawEllipse (ledX - ledD * 0.5f + 0.6f, (float) r.getCentreY() - ledD * 0.5f + 0.6f,
                                   ledD - 1.2f, ledD - 1.2f, 1.2f);
                }
                if (selected == id)
                {
                    const auto active = juce::Rectangle<int> (r.getRight() - 54, r.getY(), 37, r.getHeight());
                    g.setColour (kAccent);
                    g.setFont (uiFont (9.0f, true));
                    g.drawText ("Active", active, juce::Justification::centred, false);
                    textRight = active.getX() - 4;
                }
                else
                {
                    const float gripX = (float) r.getRight() - 29.0f;
                    g.setColour (kTextDim);
                    for (int gripRow = 0; gripRow < 3; ++gripRow)
                    {
                        const float gripY = (float) r.getCentreY() + ((float) gripRow - 1.0f) * 3.0f;
                        g.drawLine (gripX - 3.0f, gripY, gripX + 3.0f, gripY, 1.0f);
                    }
                    textRight = r.getRight() - 37;
                }
            }
            if (! effectsOnly && enabled && id == (int) Module::pitch && selected != id)
                textRight -= 36;
            g.setColour (enabled ? kText : kTextSoft);
            g.setFont (uiFont (effectsOnly ? 11.0f : 10.5f, selected == id));
            g.drawText (moduleNames[(size_t) id], textLeft, r.getY(), textRight - textLeft, r.getHeight(),
                        juce::Justification::centredLeft, false);

            if (! effectsOnly && enabled && id == (int) Module::pitch)
            {
                const int tagRight = r.getRight() - (selected == id ? 58 : 38);
                g.setColour (kTextDim);
                g.setFont (capsFont (8.5f));
                g.drawText ("40 ms", tagRight - 34, r.getY(), 34, r.getHeight(),
                            juce::Justification::centredRight, false);
            }

            if (effectsOnly)
            {
                const float cx = (float) r.getRight() - 13.0f;
                const float cy = (float) r.getCentreY();
                g.setColour (selected == id ? kTextSoft : kTextDim);
                g.drawLine (cx - 3.0f, cy - 3.0f, cx + 3.0f, cy + 3.0f, 1.3f);
                g.drawLine (cx + 3.0f, cy - 3.0f, cx - 3.0f, cy + 3.0f, 1.3f);
            }
            else if (effectsOnly && id != (int) Module::limiter && selected == id)
            {
                const int right = r.getRight();
                const auto at = std::find (orderCache.begin(), orderCache.end(), id);
                bool canMoveUp = false, canMoveDown = false;
                for (auto it = at; it != orderCache.begin();)
                {
                    --it;
                    if (moduleGroup (*it) != moduleGroup (id)) break;
                    if (enabledCache[(size_t) *it]) { canMoveUp = true; break; }
                }
                for (auto it = at + 1; it != orderCache.end(); ++it)
                {
                    if (moduleGroup (*it) != moduleGroup (id)) break;
                    if (enabledCache[(size_t) *it]) { canMoveDown = true; break; }
                }
                g.setColour (canMoveUp ? kTextSoft : kTextMuted.withAlpha (0.45f)); g.setFont (uiFont (11, true));
                g.drawText (juce::String::charToString (0x2191), right - 40, r.getY(), 18, r.getHeight(), juce::Justification::centred, false);
                g.setColour (canMoveDown ? kTextSoft : kTextMuted.withAlpha (0.45f));
                g.drawText (juce::String::charToString (0x2193), right - 21, r.getY(), 18, r.getHeight(), juce::Justification::centred, false);
            }
            y += rowHeight();
            if (! effectsOnly) ++sequence;
        }
    }
    if (! effectsOnly)
    {
        if (y >= viewTop && y + 24 <= viewBottom)
        {
            g.setColour (kCardBorder);
            g.fillRect (15, y + 1, getWidth() - 30, 1);
            g.setColour (kTextDim); g.setFont (groupFont());
            g.drawText ("SYSTEM", 16, y + 2, getWidth() - 32, 19,
                        juce::Justification::centredLeft, false);
        }
        y += 24;
        const auto r = rowBounds (moduleCount);
        const bool globalFullyVisible = r.getY() >= viewTop && r.getBottom() <= viewBottom;
        if (globalFullyVisible && selected == moduleCount)
        {
            g.setColour (kAccentFill); g.fillRoundedRectangle (r.toFloat(), 6.0f);
            g.setColour (kAmberBorder); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 6.0f, 1.0f);
        }
        if (globalFullyVisible)
        {
            const float ledD = 7.0f;
            g.setColour (selected == moduleCount ? kAccent : juce::Colour (0xFF4A5160));
            g.fillEllipse ((float) r.getRight() - 11.0f - ledD * 0.5f,
                           (float) r.getCentreY() - ledD * 0.5f, ledD, ledD);
            g.setColour (selected == moduleCount ? kText : kTextSoft); g.setFont (uiFont (11.0f, selected == moduleCount));
            g.drawText ("Global controls", r.getX() + 12, r.getY(), r.getWidth() - 36, r.getHeight(),
                        juce::Justification::centredLeft, false);
        }
    }
}

//==============================================================================
void ChainStripViewport::paintOverChildren (juce::Graphics& g)
{
    auto* viewed = getViewedComponent();
    if (viewed == nullptr || viewed->getWidth() <= getWidth()) return;
    const int fadeWidth = juce::jmin (24, getWidth() / 8);
    if (getViewPositionX() > 0)
    {
        juce::ColourGradient fade (kCard, 2.0f, 0.0f, kCard.withAlpha (0.0f), (float) fadeWidth, 0.0f, false);
        g.setGradientFill (fade);
        g.fillRect (0, 0, fadeWidth, getHeight());
    }
    if (getViewPositionX() + getWidth() < viewed->getWidth())
    {
        juce::ColourGradient fade (kCard.withAlpha (0.0f), (float) (getWidth() - fadeWidth), 0.0f,
                                  kCard, (float) (getWidth() - 2), 0.0f, false);
        g.setGradientFill (fade);
        g.fillRect (getWidth() - fadeWidth, 0, fadeWidth, getHeight());
    }
}

SignalChainBar::SignalChainBar (TurdPolishAudioProcessor& p) : proc (p)
{
    setWantsKeyboardFocus (true);
    setTitle ("Signal chain. Use left and right arrows to reorder, up and down to select, A to add a processor, and G for Global controls.");
    setTooltip ("Select a processor to edit it. Drag a tab to reorder, or hover an arrow between processors to insert one. Bypassed processors stay in the chain.");
    refreshEnabledStates();
}

bool SignalChainBar::hasUninsertedModules() const noexcept
{
    for (int module = 0; module < moduleCount; ++module)
        if (module != (int) Module::limiter && ! insertedCache[(size_t) module])
            return true;
    return false;
}

int SignalChainBar::tabWidth (int module) const
{
    const auto font = uiFont (11.5f, module == selected);
    const float textWidth = juce::GlyphArrangement::getStringWidth (font, moduleNames[(size_t) module]);
    return juce::jlimit (118, 196, juce::roundToInt (textWidth + 58.0f));
}

std::vector<int> SignalChainBar::visibleModules (int excluding) const
{
    std::vector<int> visible;
    visible.reserve (moduleCount);
    for (const int module : orderCache)
        if (module != excluding && insertedCache[(size_t) module]) visible.push_back (module);
    if (std::find (visible.begin(), visible.end(), (int) Module::limiter) == visible.end())
        visible.push_back ((int) Module::limiter);
    return visible;
}

int SignalChainBar::getContentWidth() const
{
    const auto visible = visibleModules();
    int width = leadingGapPx + trailingPadPx;
    for (size_t i = 0; i < visible.size(); ++i)
    {
        width += tabWidth (visible[i]);
        if (i + 1 < visible.size()) width += connectorGapPx;
    }
    return width;
}

juce::Rectangle<int> SignalChainBar::rowBounds (int module) const
{
    if (! juce::isPositiveAndBelow (module, moduleCount) || ! insertedCache[(size_t) module]) return {};
    int x = leadingGapPx;
    for (const int id : visibleModules())
    {
        const auto bounds = juce::Rectangle<int> (x, 6, tabWidth (id), 34);
        if (id == module) return bounds;
        x += bounds.getWidth() + connectorGapPx;
    }
    return {};
}

juce::Rectangle<int> SignalChainBar::statusIndicatorBounds (int module) const
{
    const auto row = rowBounds (module);
    return row.isEmpty() ? juce::Rectangle<int>()
        : juce::Rectangle<int> (row.getX() + 14, row.getCentreY() - 4, 8, 8);
}

juce::Rectangle<int> SignalChainBar::dragHandleBounds (int module) const
{
    const auto row = rowBounds (module);
    return row.isEmpty() || module == (int) Module::limiter ? juce::Rectangle<int>()
        : juce::Rectangle<int> (row.getRight() - 16, row.getCentreY() - 5, 8, 10);
}

juce::Rectangle<int> SignalChainBar::pinIndicatorBounds (int module) const
{
    const auto row = rowBounds (module);
    return row.isEmpty() || module != (int) Module::limiter ? juce::Rectangle<int>()
        : juce::Rectangle<int> (row.getRight() - 20, row.getCentreY() - 7, 14, 14);
}

void SignalChainBar::setSelected (int module)
{
    if (selected == module) return;
    selected = module;
    scrollSelectionIntoView();
    repaint();
}

void SignalChainBar::refreshEnabledStates()
{
    bool membershipChanged = false;
    bool changed = false;
    const auto params = proc.getDisplayedChainParams();
    const auto order = resolveModuleOrder (params.modulePositions, params.chainOrder);
    if (order != orderCache) { orderCache = order; changed = true; }
    for (int id = 0; id < moduleCount; ++id)
    {
        const auto* value = proc.getAPVTS().getRawParameterValue (moduleEnabledId (id));
        const bool enabled = value != nullptr && value->load (std::memory_order_relaxed) > 0.5f;
        const bool inserted = proc.isModuleInserted (id);
        if (enabledCache[(size_t) id] != enabled) { enabledCache[(size_t) id] = enabled; changed = true; }
        if (insertedCache[(size_t) id] != inserted)
        {
            insertedCache[(size_t) id] = inserted;
            membershipChanged = changed = true;
        }
    }
    if (membershipChanged && getWidth() > 0)
        setSize (getContentWidth(), getContentHeight());
    if (changed) repaint();
}

void SignalChainBar::scrollSelectionIntoView()
{
    auto* viewport = findParentComponentOfClass<juce::Viewport>();
    const auto bounds = rowBounds (selected);
    if (viewport == nullptr || bounds.isEmpty()) return;
    const int left = viewport->getViewPositionX();
    const int right = left + viewport->getWidth();
    if (bounds.getX() < left)
        viewport->setViewPosition (bounds.getX(), 0);
    else if (bounds.getRight() > right)
        viewport->setViewPosition (bounds.getRight() - viewport->getWidth(), 0);
}

void SignalChainBar::setParameter (const char* id, float value)
{
    if (auto* parameter = proc.getAPVTS().getParameter (id))
    {
        const float normalized = parameter->convertTo0to1 (value);
        if (std::abs (parameter->getValue() - normalized) < 0.00001f) return;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (normalized);
        parameter->endChangeGesture();
    }
}

void SignalChainBar::writeOrder (const ModuleOrder& order)
{
    setParameter (pid::chainOrder, 0.0f);
    for (int position = 0; position < moduleCount; ++position)
        setParameter (modulePositionIds[(size_t) order[(size_t) position]], (float) position);
    refreshEnabledStates();
}

void SignalChainBar::resetOrder()
{
    for (int module = 0; module < moduleCount; ++module)
        setParameter (modulePositionIds[(size_t) module], (float) defaultModulePositions[(size_t) module]);
    setParameter (pid::chainOrder, 0.0f);
    refreshEnabledStates();
}

void SignalChainBar::openOrderMenu (juce::Component* anchor)
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    menu.addSectionHeader ("Processor order");
    if (orderCache != defaultModuleOrder)
        menu.addSectionHeader ("Custom order changes how processors interact.");
    else
        menu.addSectionHeader ("Default signal path");
    menu.addItem (1, "Reset to default order", orderCache != defaultModuleOrder);
    juce::Component::SafePointer<SignalChainBar> safe (this);
    auto* target = anchor;
    if (target == nullptr)
        if (auto* parent = getParentComponent())
            target = parent->findChildWithID ("signal-chain-order");
    if (target == nullptr) target = this;
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target), [safe] (int result)
    {
        if (safe != nullptr && result == 1) safe->resetOrder();
    });
}

int SignalChainBar::gapCentreX (int gap) const
{
    const auto visible = visibleModules();
    if (visible.empty() || gap <= 0) return leadingGapPx / 2;
    if (gap >= (int) visible.size()) return rowBounds (visible.back()).getRight() + trailingPadPx / 2;
    return (rowBounds (visible[(size_t) gap - 1]).getRight()
            + rowBounds (visible[(size_t) gap]).getX()) / 2;
}

int SignalChainBar::gapAtX (int x) const
{
    const auto visible = visibleModules();
    if (visible.empty()) return -1;
    if (x >= 0 && x < leadingGapPx) return 0;
    for (int gap = 1; gap < (int) visible.size(); ++gap)
        if (std::abs (x - gapCentreX (gap)) <= connectorGapPx / 2) return gap;
    return -1;
}

juce::Rectangle<float> SignalChainBar::plusIndicatorBounds (int gap) const
{
    const auto visible = visibleModules();
    if (gap < 0 || gap >= (int) visible.size()) return {};
    const float cx = (float) gapCentreX (gap);
    constexpr float cy = 23.0f;
    return { cx - plusDiameterPx * 0.5f, cy - plusDiameterPx * 0.5f, plusDiameterPx, plusDiameterPx };
}

void SignalChainBar::moveModuleToGap (int module, int requestedGap)
{
    if (! juce::isPositiveAndBelow (module, moduleCount) || module == (int) Module::limiter) return;
    auto visible = visibleModules();
    const auto sourceIt = std::find (visible.begin(), visible.end(), module);
    const int sourceIndex = sourceIt == visible.end() ? -1 : (int) std::distance (visible.begin(), sourceIt);
    if (sourceIndex >= 0 && requestedGap > sourceIndex) --requestedGap;
    auto remaining = visibleModules (module);
    requestedGap = juce::jlimit (0, juce::jmax (0, (int) remaining.size() - 1), requestedGap);

    const int targetModule = requestedGap < (int) remaining.size()
        ? remaining[(size_t) requestedGap] : (int) Module::limiter;
    std::vector<int> movable (orderCache.begin(), orderCache.end() - 1);
    const auto current = std::find (movable.begin(), movable.end(), module);
    if (current != movable.end()) movable.erase (current);
    const auto target = std::find (movable.begin(), movable.end(), targetModule);
    const int targetIndex = target == movable.end() ? (int) movable.size()
                                                     : (int) std::distance (movable.begin(), target);
    movable.insert (movable.begin() + targetIndex, module);
    ModuleOrder next {};
    std::copy (movable.begin(), movable.end(), next.begin());
    next.back() = (int) Module::limiter;
    writeOrder (next);
}

void SignalChainBar::moveModule (int module, int direction)
{
    if (! juce::isPositiveAndBelow (module, moduleCount) || module == (int) Module::limiter) return;
    const auto visible = visibleModules();
    const auto current = std::find (visible.begin(), visible.end(), module);
    if (current == visible.end()) return;
    const int index = (int) std::distance (visible.begin(), current);
    if (direction < 0 && index > 0)
        moveModuleToGap (module, index - 1);
    else if (direction > 0 && index + 1 < (int) visible.size()
             && visible[(size_t) index + 1] != (int) Module::limiter)
        moveModuleToGap (module, index + 2);
}

void SignalChainBar::insertModule (int module, int gap)
{
    if (! juce::isPositiveAndBelow (module, moduleCount) || module == (int) Module::limiter
        || proc.isModuleInserted (module)) return;
    moveModuleToGap (module, gap);
    proc.setModuleInserted (module, true);
    setParameter (moduleEnabledId (module), 1.0f);
    refreshEnabledStates();
    setSelected (module);
    if (onSelect) onSelect (module);
}

void SignalChainBar::removeModule (int module)
{
    if (! juce::isPositiveAndBelow (module, moduleCount) || module == (int) Module::limiter) return;
    proc.setModuleInserted (module, false);
    setParameter (moduleEnabledId (module), 0.0f);
    refreshEnabledStates();
    if (selected == module)
    {
        selected = (int) Module::limiter;
        if (onSelect) onSelect (selected);
    }
}

void SignalChainBar::insertModuleInRecommendedSlot (int module)
{
    if (! juce::isPositiveAndBelow (module, moduleCount) || module == (int) Module::limiter
        || proc.isModuleInserted (module)) return;
    if (orderCache != defaultModuleOrder)
    {
        insertModule (module, juce::jmax (0, (int) visibleModules().size() - 1));
        return;
    }
    proc.setModuleInserted (module, true);
    setParameter (moduleEnabledId (module), 1.0f);
    refreshEnabledStates();
    setSelected (module);
    if (onSelect) onSelect (module);
}

juce::PopupMenu SignalChainBar::buildAddMenu (bool& any) const
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    any = false;
    for (int group = 0; group < 4; ++group)
    {
        juce::PopupMenu groupMenu;
        groupMenu.setLookAndFeel (&getLookAndFeel());
        for (const int module : defaultModuleOrder)
            if (module != (int) Module::limiter && moduleDisplayGroup (module) == group
                && ! proc.isModuleInserted (module))
                groupMenu.addItem (module + 1, moduleNames[(size_t) module]);
        if (groupMenu.getNumItems() > 0)
        {
            menu.addSubMenu (moduleGroupNames[(size_t) group], groupMenu);
            any = true;
        }
    }
    if (! any) menu.addItem (1000, "All movable processors are inserted", false);
    return menu;
}

void SignalChainBar::openAddMenu (juce::Component* anchor)
{
    bool any = false;
    auto menu = buildAddMenu (any);
    juce::Component::SafePointer<SignalChainBar> safe (this);
    auto* target = anchor;
    if (target == nullptr)
        if (auto* viewport = findParentComponentOfClass<juce::Viewport>())
            if (auto* parent = viewport->getParentComponent())
                target = parent->findChildWithID ("signal-chain-add");
    if (target == nullptr) target = this;
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (target),
        [safe] (int result)
        {
            if (safe != nullptr && result > 0 && result <= moduleCount)
                safe->insertModuleInRecommendedSlot (result - 1);
        });
}

void SignalChainBar::showAddMenu (int gap)
{
    bool any = false;
    auto menu = buildAddMenu (any);
    activeMenuGap = gap;
    repaint();
    juce::Component::SafePointer<SignalChainBar> safe (this);
    const auto target = localAreaToGlobal (juce::Rectangle<int> (gapCentreX (gap) - 2, 6, 4, 34));
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (target),
        [safe, gap] (int result)
        {
            if (safe == nullptr) return;
            safe->activeMenuGap = -1;
            safe->repaint();
            if (result > 0 && result <= moduleCount)
                safe->insertModule (result - 1, gap);
        });
}

void SignalChainBar::paint (juce::Graphics& g)
{
    CardComponent::paint (g);
    const auto visible = visibleModules();
    const int activePlusGap = hoveredGap >= 0 ? hoveredGap : activeMenuGap;
    for (int gap = 0; gap < (int) visible.size(); ++gap)
    {
        const bool showPlus = ! dragging && gap == activePlusGap;
        const float cx = (float) gapCentreX (gap);
        constexpr float cy = 23.0f;
        if (gap == dropGap)
        {
            g.setColour (kAccent);
            g.fillRoundedRectangle (cx - 1.5f, 4.0f, 3.0f, 38.0f, 1.5f);
        }
        else if (showPlus)
        {
            const auto circle = plusIndicatorBounds (gap);
            g.setColour (kAmberBg);
            g.fillEllipse (circle);
            g.setColour (kAccent);
            g.drawEllipse (circle.reduced (0.5f), 1.1f);
            g.drawLine (cx - 3.5f, cy, cx + 3.5f, cy, 1.4f);
            g.drawLine (cx, cy - 3.5f, cx, cy + 3.5f, 1.4f);
        }
        else if (gap > 0)
        {
            juce::Path arrow;
            arrow.startNewSubPath (cx - 5.0f, cy);
            arrow.lineTo (cx + 4.2f, cy);
            arrow.startNewSubPath (cx + 1.0f, cy - 3.3f);
            arrow.lineTo (cx + 4.6f, cy);
            arrow.lineTo (cx + 1.0f, cy + 3.3f);
            g.setColour (kTextDim.interpolatedWith (kTextSoft, 0.35f));
            g.strokePath (arrow, juce::PathStrokeType (1.35f, juce::PathStrokeType::curved,
                                                       juce::PathStrokeType::rounded));
        }
    }
    for (const int module : visible)
    {
        const auto bounds = rowBounds (module);
        const bool isSelected = selected == module;
        const bool enabled = enabledCache[(size_t) module];
        g.setColour (isSelected ? kAccentFill : (enabled ? kControl : kInset));
        g.fillRoundedRectangle (bounds.toFloat(), 7.0f);
        g.setColour (isSelected ? kAmberBorder : kCardBorder);
        g.drawRoundedRectangle (bounds.toFloat().reduced (0.5f), 7.0f, 1.0f);
        const auto indicator = statusIndicatorBounds (module).toFloat();
        const float led = indicator.getWidth();
        const float ledX = indicator.getX();
        const float ledY = indicator.getY();
        if (enabled)
        {
            g.setColour (kAccent);
            g.fillEllipse (ledX, ledY, led, led);
        }
        else
        {
            g.setColour (kTextDim);
            g.drawEllipse (ledX + 0.6f, ledY + 0.6f, led - 1.2f, led - 1.2f, 1.2f);
        }
        const int rightInset = hoveredModule == module && module != (int) Module::limiter ? 34 : 24;
        g.setColour (enabled ? kText : kTextDim);
        g.setFont (uiFont (11.5f, isSelected));
        g.drawFittedText (moduleNames[(size_t) module], bounds.getX() + 28, bounds.getY(),
                          bounds.getWidth() - 28 - rightInset, bounds.getHeight(),
                          juce::Justification::centredLeft, 1, 0.92f);
        if (module != (int) Module::limiter)
        {
            const auto handle = dragHandleBounds (module).toFloat();
            const float gripX = handle.getCentreX();
            g.setColour (isSelected ? kTextSoft : kTextDim);
            for (int row = -1; row <= 1; ++row)
            {
                const float y = (float) bounds.getCentreY() + (float) row * 4.0f;
                g.fillEllipse (gripX - 2.0f, y - 1.0f, 2.0f, 2.0f);
                g.fillEllipse (gripX + 2.0f, y - 1.0f, 2.0f, 2.0f);
            }
        }
        else
        {
            const auto lock = pinIndicatorBounds (module).toFloat();
            const float cx = lock.getCentreX();
            const float cy = lock.getCentreY();
            g.setColour (kTextSoft);
            g.drawVerticalLine ((int) (cx - 3.0f), cy - 5.0f, cy - 1.0f);
            g.drawVerticalLine ((int) (cx + 3.0f), cy - 5.0f, cy - 1.0f);
            g.drawHorizontalLine ((int) (cy - 5.0f), cx - 3.0f, cx + 3.0f);
            g.drawRoundedRectangle (cx - 5.0f, cy - 1.0f, 10.0f, 7.0f, 1.5f, 1.2f);
            g.fillEllipse (cx - 1.0f, cy + 1.0f, 2.0f, 2.0f);
        }
        if (hoveredModule == module && module != (int) Module::limiter)
        {
            const float x = (float) bounds.getRight() - 27.0f;
            const float y = (float) bounds.getCentreY();
            g.setColour (kStatusWarn.withAlpha (0.15f));
            g.fillEllipse (x - 7.0f, y - 7.0f, 14.0f, 14.0f);
            g.setColour (kStatusWarn);
            g.drawLine (x - 3.0f, y - 3.0f, x + 3.0f, y + 3.0f, 1.2f);
            g.drawLine (x + 3.0f, y - 3.0f, x - 3.0f, y + 3.0f, 1.2f);
        }
    }
}

void SignalChainBar::mouseDown (const juce::MouseEvent& event)
{
    grabKeyboardFocus();
    pressedStatusModule = -1;
    for (const int module : visibleModules())
    {
        const auto bounds = rowBounds (module);
        if (! bounds.contains (event.getPosition())) continue;
        if (statusIndicatorBounds (module).expanded (5, 5).contains (event.getPosition()))
        {
            pressedStatusModule = module;
            dragModule = -1;
            dragging = false;
            return;
        }
        if (hoveredModule == module && module != (int) Module::limiter
            && event.x >= bounds.getRight() - 34)
        {
            removeModule (module);
            return;
        }
        setSelected (module);
        if (onSelect) onSelect (module);
        dragModule = module == (int) Module::limiter ? -1 : module;
        dragging = false;
        dropGap = -1;
        setMouseCursor (dragModule >= 0 ? juce::MouseCursor::DraggingHandCursor
                                         : juce::MouseCursor::PointingHandCursor);
        return;
    }
    if (const int gap = gapAtX (event.x); gap >= 0)
    {
        stopTimer();
        pendingHoveredGap = -1;
        hoveredGap = gap;
        repaint();
        showAddMenu (gap);
        return;
    }
}

void SignalChainBar::mouseMove (const juce::MouseEvent& event)
{
    int moduleUnderPointer = -1;
    for (const int module : visibleModules())
        if (rowBounds (module).contains (event.getPosition())) { moduleUnderPointer = module; break; }
    const int gap = (moduleUnderPointer < 0 && event.y >= 4 && event.y <= 42) ? gapAtX (event.x) : -1;
    if (hoveredModule != moduleUnderPointer)
    {
        hoveredModule = moduleUnderPointer;
        repaint();
    }
    if (gap < 0)
    {
        stopTimer();
        pendingHoveredGap = -1;
        if (hoveredGap >= 0)
        {
            hoveredGap = -1;
            repaint();
        }
    }
    else if (gap != hoveredGap && gap != pendingHoveredGap)
    {
        pendingHoveredGap = gap;
        stopTimer();
        startTimer (110);
    }
    setMouseCursor ((moduleUnderPointer >= 0 || gap >= 0) ? juce::MouseCursor::PointingHandCursor
                                                          : juce::MouseCursor::NormalCursor);
}

void SignalChainBar::mouseExit (const juce::MouseEvent&)
{
    stopTimer();
    hoveredModule = hoveredGap = -1;
    pendingHoveredGap = -1;
    repaint();
}

void SignalChainBar::timerCallback()
{
    stopTimer();
    if (hoveredGap != pendingHoveredGap)
    {
        hoveredGap = pendingHoveredGap;
        repaint();
    }
}

void SignalChainBar::mouseDrag (const juce::MouseEvent& event)
{
    if (dragModule < 0 || ! event.mouseWasDraggedSinceMouseDown()) return;
    stopTimer();
    hoveredGap = pendingHoveredGap = -1;
    dragging = true;
    dropGap = gapAtX (event.x);
    repaint();
}

void SignalChainBar::mouseUp (const juce::MouseEvent& event)
{
    if (juce::isPositiveAndBelow (pressedStatusModule, moduleCount))
    {
        const int module = pressedStatusModule;
        const bool releasedOnStatus = statusIndicatorBounds (module).expanded (5, 5)
            .contains (event.getPosition());
        pressedStatusModule = -1;
        if (releasedOnStatus)
        {
            const auto* enabled = proc.getAPVTS().getRawParameterValue (moduleEnabledId (module));
            const bool shouldEnable = enabled == nullptr || enabled->load (std::memory_order_relaxed) <= 0.5f;
            setParameter (moduleEnabledId (module), shouldEnable ? 1.0f : 0.0f);
            setSelected (module);
            refreshEnabledStates();
            if (onSelect) onSelect (module);
        }
        repaint();
        return;
    }
    if (dragging && dropGap >= 0) moveModuleToGap (dragModule, dropGap);
    dragModule = dropGap = -1;
    dragging = false;
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    repaint();
}

void SignalChainBar::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (auto* viewport = findParentComponentOfClass<juce::Viewport>())
        viewport->setViewPosition (juce::jmax (0, viewport->getViewPositionX()
            - juce::roundToInt ((wheel.deltaX != 0.0f ? wheel.deltaX : wheel.deltaY) * 90.0f)), 0);
}

bool SignalChainBar::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress ('o', juce::ModifierKeys::noModifiers, 0))
    {
        auto* anchor = getParentComponent() != nullptr
            ? getParentComponent()->findChildWithID ("signal-chain-order") : nullptr;
        openOrderMenu (anchor);
        return true;
    }
    if (key == juce::KeyPress ('a', juce::ModifierKeys::noModifiers, 0))
    {
        juce::Component* anchor = nullptr;
        if (auto* viewport = findParentComponentOfClass<juce::Viewport>())
            if (auto* parent = viewport->getParentComponent())
                anchor = parent->findChildWithID ("signal-chain-add");
        openAddMenu (anchor);
        return true;
    }
    if (key == juce::KeyPress ('g', juce::ModifierKeys::noModifiers, 0))
    {
        if (onSelect) onSelect (moduleCount);
        return true;
    }
    if (key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey)
    {
        if (onSelect) onSelect (selected);
        return true;
    }
    const bool left = key.getKeyCode() == juce::KeyPress::leftKey;
    const bool right = key.getKeyCode() == juce::KeyPress::rightKey;
    if (left || right)
    {
        if (key.getModifiers().isShiftDown())
            moveModule (selected, left ? -1 : 1);
        else
        {
            const auto visible = visibleModules();
            const auto current = std::find (visible.begin(), visible.end(), selected);
            const int index = current == visible.end() ? 0 : (int) std::distance (visible.begin(), current);
            const int next = juce::jlimit (0, (int) visible.size() - 1,
                index + (left ? -1 : 1));
            setSelected (visible[(size_t) next]);
            if (onSelect) onSelect (selected);
        }
        return true;
    }
    const int keyCode = key.getKeyCode();
    if (keyCode == juce::KeyPress::upKey || keyCode == juce::KeyPress::downKey
        || keyCode == juce::KeyPress::homeKey || keyCode == juce::KeyPress::endKey)
    {
        const auto visible = visibleModules();
        if (visible.empty()) return false;
        const auto current = std::find (visible.begin(), visible.end(), selected);
        int index = current == visible.end() ? 0 : (int) std::distance (visible.begin(), current);
        if (keyCode == juce::KeyPress::homeKey) index = 0;
        else if (keyCode == juce::KeyPress::endKey) index = (int) visible.size() - 1;
        else index = juce::jlimit (0, (int) visible.size() - 1,
            index + (keyCode == juce::KeyPress::upKey ? -1 : 1));
        setSelected (visible[(size_t) index]);
        if (onSelect) onSelect (selected);
        return true;
    }
    return false;
}

//==============================================================================
namespace
{
const char* eqNodeFrequency (int i)
{ return i == 0 ? pid::eqHpfFreq : i <= 4 ? pid::eqFreq[i-1] : pid::extraEqFreq[i-5]; }
const char* eqNodeGain (int i) { return i <= 4 ? pid::eqGain[i-1] : pid::extraEqGain[i-5]; }
const char* eqNodeQ (int i) { return i <= 4 ? pid::eqQ[i-1] : pid::extraEqQ[i-5]; }

struct EqRegion
{
    float low, high;
    const char* name;
    const char* range;
    const char* description;
    juce::uint32 colour;
};

// Approximate listening regions, used only for the visual guide.
constexpr std::array<EqRegion, 8> eqRegions {{
    { 20, 80, "Rumble", "20-80 Hz", "Low vibration and handling noise.", 0xff7798df },
    { 80, 250, "Warmth", "80-250 Hz", "Low-end body and warmth.", 0xff6faee2 },
    { 250, 500, "Boxiness", "250-500 Hz", "A hollow or boxy low-mid sound.", 0xff58c1ce },
    { 500, 1000, "Nasal", "500-1k Hz", "Nose-like midrange resonance.", 0xff58c6a5 },
    { 1000, 2000, "Clarity", "1-2k Hz", "Speech definition and articulation.", 0xff82c887 },
    { 2000, 5000, "Presence", "2-5k Hz", "Forwardness and speech presence.", 0xffc6c56a },
    { 5000, 10000, "Sibilance", "5-10k Hz", "S and sh sounds, brightness and harshness.", 0xffe6a668 },
    { 10000, 20000, "Air", "10-20k Hz", "High-frequency openness and air.", 0xffdf87a8 }
}};
}

VisualEq::VisualEq (TurdPolishAudioProcessor& p) : proc (p)
{
    auto setup = [this] (juce::Slider& slider, juce::Label& label, const juce::String& name)
    {
        slider.setSliderStyle (juce::Slider::LinearHorizontal);
        slider.setWantsKeyboardFocus (true);
        slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 24);
        slider.setColour (juce::Slider::trackColourId, kAccent);
        slider.setColour (juce::Slider::thumbColourId, kAccent);
        label.setText (name, juce::dontSendNotification);
        label.setColour (juce::Label::textColourId, kTextSoft);
        label.setFont (uiFont (12));
        addAndMakeVisible (slider);
        addAndMakeVisible (label);
    };
    setup (frequency, frequencyLabel, "Frequency");
    setup (gain, gainLabel, "Level");
    setup (width, widthLabel, "Width (Q)");
    frequency.onValueChange = [this] { setNodeValue (eqNodeFrequency (selected), (float) frequency.getValue()); };
    gain.onValueChange = [this] { if (selected > 0) setNodeValue (eqNodeGain (selected), (float) gain.getValue()); };
    width.onValueChange = [this] { if (selected > 0) setNodeValue (eqNodeQ (selected), (float) width.getValue()); };
    const std::array<const char*, 7> names { "High-pass", "1 - Low", "2 - Low mid", "3 - Presence", "4 - High", "5 - Mid bell", "6 - High shelf" };
    for (int i = 0; i < (int) names.size(); ++i) bandSelector.addItem (names[i], i+1);
    bandSelector.onChange = [this] { if (bandSelector.getSelectedId() > 0) selectBand (bandSelector.getSelectedId()-1); };
    addAndMakeVisible (bandSelector);
    extraEnabled.setButtonText ("Enabled");
    extraEnabled.onClick = [this]
    {
        if (selected < 5) return;
        if (auto* p = proc.getAPVTS().getParameter (pid::extraEqEnabled[selected-5]))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (extraEnabled.getToggleState() ? 1.0f : 0.0f);
            p->endChangeGesture();
        }
    };
    addAndMakeVisible (extraEnabled);
    hint.setText ("Drag a dot to shape the sound. Width controls how much of the spectrum it affects.", juce::dontSendNotification);
    hint.setFont (uiFont (11));
    hint.setColour (juce::Label::textColourId, kTextDim);
    addAndMakeVisible (hint);
    selectBand (1);
    startTimerHz (20);
}

float VisualEq::value (const char* id) const
{
    const auto p = proc.getDisplayedChainParams();
    for (int i = 0; i < 4; ++i)
    {
        if (std::strcmp (id, pid::eqFreq[i]) == 0) return p.eqFreq[i];
        if (std::strcmp (id, pid::eqGain[i]) == 0) return p.eqGain[i];
        if (std::strcmp (id, pid::eqQ[i]) == 0) return p.eqQ[i];
    }
    return proc.getAPVTS().getRawParameterValue (id)->load();
}

void VisualEq::selectBand (int band)
{
    selected = juce::jlimit (0, 6, band);
    bandSelector.setSelectedId (selected + 1, juce::dontSendNotification);
    extraEnabled.setVisible (selected >= 5);
    if (selected >= 5) extraEnabled.setToggleState (value (pid::extraEqEnabled[selected-5]) > .5f, juce::dontSendNotification);
    auto& state = proc.getAPVTS();
    auto configure = [&] (juce::Slider& slider, const char* id)
    {
        if (auto* p = state.getParameter (id))
        {
            const auto& range = p->getNormalisableRange();
            slider.setRange (range.start, range.end, range.interval);
            slider.setSkewFactor (range.skew);
            slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
            slider.setValue (value (id), juce::dontSendNotification);
        }
    };
    configure (frequency, eqNodeFrequency (selected));
    frequency.setTextValueSuffix (" Hz");
    gain.setVisible (selected != 0); gainLabel.setVisible (selected != 0);
    width.setVisible (selected != 0); widthLabel.setVisible (selected != 0);
    if (selected != 0)
    {
        configure (gain, eqNodeGain (selected));
        configure (width, eqNodeQ (selected));
        gain.setTextValueSuffix (" dB");
    }
    resized();
    repaint();
}

void VisualEq::enableSelectedExtra()
{
    if (selected < 5 || value (pid::extraEqEnabled[selected-5]) > .5f) return;
    if (auto* p = proc.getAPVTS().getParameter (pid::extraEqEnabled[selected-5]))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (1);
        p->endChangeGesture();
        extraEnabled.setToggleState (true, juce::dontSendNotification);
    }
}

void VisualEq::setNodeValue (const char* id, float v)
{
    enableSelectedExtra();
    proc.setDisplayedEqValue (id, v);
}

juce::Rectangle<float> VisualEq::plotBounds() const
{
    const float bottomChrome = getWidth() >= 460 ? 128.0f : 154.0f;
    return { 32.0f, 38.0f, std::max (20.0f, (float) getWidth() - 42.0f),
             std::max (48.0f, (float) getHeight() - bottomChrome) };
}
float VisualEq::xForHz (float hz) const
{
    auto b = plotBounds();
    return b.getX() + b.getWidth() * std::log (std::max (20.0f, hz) / 20.0f) / std::log (1000.0f);
}
float VisualEq::hzForX (float x) const
{
    auto b = plotBounds();
    return 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (x-b.getX()) / b.getWidth()));
}
float VisualEq::yForDb (float db) const
{
    auto b = plotBounds();
    return b.getBottom() - (db + 12.0f) / 24.0f * b.getHeight();
}

void VisualEq::paint (juce::Graphics& g)
{
    auto b = plotBounds();
    g.setColour (kInset);
    g.fillRoundedRectangle (b, 8.0f);
    for (int i = 0; i < (int) eqRegions.size(); ++i)
    {
        const auto& region = eqRegions[i];
        const float left = xForHz (region.low), right = xForHz (region.high);
        if (hoveredRegion == i)
        {
            g.setColour (kAccent.withAlpha (0.06f));
            g.fillRect (left, b.getY(), right - left, b.getHeight());
        }
        const juce::Rectangle<float> chip (left + 1.5f, 2.0f, std::max (0.0f, right - left - 3.0f), 30.0f);
        g.setColour (hoveredRegion == i ? kHover : kControl);
        g.fillRoundedRectangle (chip, 5.0f);
        g.setColour (hoveredRegion == i ? kAmberBorder : kCardBorder);
        g.drawRoundedRectangle (chip.reduced (0.5f), 5.0f, 1.0f);
        g.setFont (uiFont (10.0f, true));
        g.setColour (kText);
        g.drawFittedText (region.name, chip.toNearestInt().withTrimmedTop (2).withHeight (14),
                          juce::Justification::centred, 1, .8f);
        g.setFont (capsFont (8.0f));
        g.setColour (kTextMuted);
        const auto rangeTxt = chip.getWidth() >= 76.0f
            ? "(" + juce::String (region.range) + ")" : juce::String (region.range);
        g.drawFittedText (rangeTxt,
                          chip.toNearestInt().withTrimmedTop (15).withHeight (13),
                          juce::Justification::centred, 1, .72f);
    }
    g.setColour (kCardBorder);
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);
    g.setFont (numFont (9.0f, false));
    for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
    {
        float y = yForDb (db);
        g.setColour (db == 0 ? kCardBorder.withAlpha (0.85f) : kCardBorder.withAlpha (0.45f));
        g.drawHorizontalLine ((int) y, b.getX() + 1.0f, b.getRight() - 1.0f);
        g.setColour (kTextDim);
        g.drawText (juce::String ((int) db), 0, (int)y - 7, 27, 14, juce::Justification::centredRight, false);
    }
    for (float hz : { 20.0f, 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f })
    {
        float x = xForHz (hz);
        g.setColour (kCardBorder.withAlpha (0.45f));
        g.drawVerticalLine ((int) x, b.getY() + 1.0f, b.getBottom() - 1.0f);
        g.setColour (kTextDim);
        juce::String label = hz >= 1000 ? juce::String ((int) (hz/1000)) + "k" : juce::String ((int) hz);
        g.drawText (label, (int)x - 17, (int)b.getBottom() + 2, 34, 14, juce::Justification::centred, false);
    }
    const double sr = std::max (22050.0, proc.getCurrentSampleRate());
    std::array<turdpolish::Biquad, 7> filters;
    filters[0].setHPF (sr, value (pid::eqHpfFreq));
    for (int i = 0; i < 4; ++i)
        filters[i+1].setPeak (sr, value (pid::eqFreq[i]), value (pid::eqGain[i]), value (pid::eqQ[i]));
    if (value (pid::extraEqEnabled[0]) > .5f)
        filters[5].setPeak (sr, value (pid::extraEqFreq[0]), value (pid::extraEqGain[0]), value (pid::extraEqQ[0]));
    if (value (pid::extraEqEnabled[1]) > .5f)
        filters[6].setHighShelf (sr, value (pid::extraEqFreq[1]), value (pid::extraEqGain[1]), value (pid::extraEqQ[1]));

    const float zeroY = yForDb (0.0f);
    juce::Path curve, curveFill, bandPreview;
    const bool showBandPreview = selected >= 0 && selected < 7
        && (selected < 5 || value (pid::extraEqEnabled[selected - 5]) > .5f);

    for (int n = 0; n <= (int) b.getWidth(); ++n)
    {
        const float px = b.getX() + (float) n;
        const float hz = hzForX (px);
        const auto z = std::polar (1.0, -2.0 * juce::MathConstants<double>::pi * hz / sr);
        double mag = 1.0;
        for (auto& f : filters)
            mag *= std::abs ((f.b0 + f.b1*z + f.b2*z*z) / (1.0 + f.a1*z + f.a2*z*z));
        const float db = (float) (20.0 * std::log10 (std::max (1e-8, mag)));
        const float y = juce::jlimit (b.getY(), b.getBottom(), yForDb (db));
        if (n == 0)
        {
            curve.startNewSubPath (px, y);
            curveFill.startNewSubPath (px, zeroY);
            curveFill.lineTo (px, y);
        }
        else
        {
            curve.lineTo (px, y);
            curveFill.lineTo (px, y);
        }
        if (showBandPreview)
        {
            const auto& bf = filters[(size_t) selected];
            const double bMag = std::abs ((bf.b0 + bf.b1*z + bf.b2*z*z) / (1.0 + bf.a1*z + bf.a2*z*z));
            const float bDb = (float) (20.0 * std::log10 (std::max (1e-8, bMag)));
            const float by = juce::jlimit (b.getY(), b.getBottom(), yForDb (bDb));
            if (n == 0) bandPreview.startNewSubPath (px, by); else bandPreview.lineTo (px, by);
        }
    }
    curveFill.lineTo (b.getRight(), zeroY);
    curveFill.closeSubPath();

    const bool enabled = value (pid::eqEnabled) > .5f;
    if (enabled)
    {
        juce::Graphics::ScopedSaveState clipSave (g);
        g.reduceClipRegion (b.reduced (1.0f).toNearestInt());
        g.setColour (kAccentFill);
        g.fillPath (curveFill);
        if (showBandPreview)
        {
            g.setColour (kAccent.withAlpha (0.40f));
            g.strokePath (bandPreview, juce::PathStrokeType (1.2f));
        }
    }
    g.setColour (enabled ? kAccent : kTextMuted);
    g.strokePath (curve, juce::PathStrokeType (2.2f));

    for (int i = 0; i < 7; ++i)
    {
        const float x = xForHz (value (eqNodeFrequency (i)));
        const float y = yForDb (i == 0 ? -3.0f : value (eqNodeGain (i)));
        const bool active = i < 5 || value (pid::extraEqEnabled[i - 5]) > .5f;
        const bool isSel = i == selected;
        if (isSel && active)
        {
            g.setColour (kAccent.withAlpha (0.28f));
            g.fillEllipse (x - 12.0f, y - 12.0f, 24.0f, 24.0f);
            g.setColour (kAccent);
            g.fillEllipse (x - 9.0f, y - 9.0f, 18.0f, 18.0f);
            g.setColour (kDark);
        }
        else if (active)
        {
            g.setColour (kCard);
            g.fillEllipse (x - 9.0f, y - 9.0f, 18.0f, 18.0f);
            g.setColour (kAccent);
            g.drawEllipse (x - 8.1f, y - 8.1f, 16.2f, 16.2f, 1.8f);
            g.setColour (kText);
        }
        else
        {
            g.setColour (kCard);
            g.fillEllipse (x - 9.0f, y - 9.0f, 18.0f, 18.0f);
            g.setColour (kTextMuted);
            g.drawEllipse (x - 8.4f, y - 8.4f, 16.8f, 16.8f, 1.2f);
            g.setColour (kTextMuted);
        }
        g.setFont (uiFont (9.5f, true));
        g.drawText (i == 0 ? "H" : juce::String (i), (int) x - 9, (int) y - 9, 18, 18,
                    juce::Justification::centred, false);
    }
}

void VisualEq::resized()
{
    int y = (int) plotBounds().getBottom() + 18;
    bandSelector.setBounds (4, y, 132, 22);
    extraEnabled.setBounds (140, y, 88, 22);
    hint.setBounds (selected >= 5 ? 232 : 140, y, std::max (20, getWidth() - (selected >= 5 ? 236 : 144)), 22);
    y += 24;
    if (getWidth() >= 460)
    {
        frequencyLabel.setBounds (4, y, 74, 24);
        frequency.setBounds (78, y, std::max (20, getWidth() - 84), 24);
        y += 26;
        const int half = (getWidth() - 16) / 2;
        gainLabel.setBounds (4, y, 48, 24);
        gain.setBounds (52, y, std::max (20, half - 52), 24);
        widthLabel.setBounds (half + 12, y, 68, 24);
        width.setBounds (half + 80, y, std::max (20, getWidth() - half - 86), 24);
    }
    else
    {
        auto row = [&] (juce::Label& label, juce::Slider& slider)
        {
            label.setBounds (5, y, 85, 23);
            slider.setBounds (90, y, std::max (20, getWidth() - 96), 23);
            y += 24;
        };
        row (frequencyLabel, frequency);
        row (gainLabel, gain);
        row (widthLabel, width);
    }
}

void VisualEq::mouseMove (const juce::MouseEvent& e)
{
    int next = -1;
    if (e.position.y >= 0 && e.position.y <= 33)
        for (int i = 0; i < (int) eqRegions.size(); ++i)
            if (e.position.x >= xForHz (eqRegions[i].low) && e.position.x <= xForHz (eqRegions[i].high))
            { next = i; break; }
    if (next != hoveredRegion) { hoveredRegion = next; repaint(); }
}

void VisualEq::mouseExit (const juce::MouseEvent&)
{
    if (hoveredRegion >= 0) { hoveredRegion = -1; repaint(); }
}

void VisualEq::mouseDown (const juce::MouseEvent& e)
{
    if (! plotBounds().contains (e.position)) return;
    int nearest = 0;
    float dist = 1.0e9f;
    for (int i = 0; i < 7; ++i)
    {
        juce::Point<float> pt (xForHz (value (eqNodeFrequency (i))),
                               yForDb (i == 0 ? -3.0f : value (eqNodeGain (i))));
        float d = pt.getDistanceFrom (e.position);
        if (d < dist) { dist = d; nearest = i; }
    }
    selectBand (nearest);
    if (dist > 28) return;
    dragging = true;
}

void VisualEq::setFromPoint (juce::Point<float> pt)
{
    auto b = plotBounds();
    float db = 12.0f - 24.0f * (pt.y - b.getY()) / b.getHeight();
    setNodeValue (eqNodeFrequency (selected), hzForX (pt.x));
    if (selected > 0) setNodeValue (eqNodeGain (selected), db);
    repaint();
}
void VisualEq::mouseDrag (const juce::MouseEvent& e) { if (dragging) setFromPoint (e.position); }
void VisualEq::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
}
void VisualEq::timerCallback()
{
    if (! isShowing()) return;
    std::array<float, 22> current {};
    current[0] = value (pid::eqHpfFreq);
    for (int i = 0; i < 4; ++i)
    {
        current[1+i*3] = value (pid::eqFreq[i]);
        current[2+i*3] = value (pid::eqGain[i]);
        current[3+i*3] = value (pid::eqQ[i]);
    }
    for (int i = 0; i < 2; ++i)
    {
        current[13+i*4] = value (pid::extraEqEnabled[i]);
        current[14+i*4] = value (pid::extraEqFreq[i]);
        current[15+i*4] = value (pid::extraEqGain[i]);
        current[16+i*4] = value (pid::extraEqQ[i]);
    }
    current[21] = value (pid::eqEnabled);
    frequency.setValue (value (eqNodeFrequency (selected)), juce::dontSendNotification);
    if (selected > 0)
    {
        gain.setValue (value (eqNodeGain (selected)), juce::dontSendNotification);
        width.setValue (value (eqNodeQ (selected)), juce::dontSendNotification);
    }
    if (selected >= 5)
        extraEnabled.setToggleState (value (pid::extraEqEnabled[selected-5]) > .5f, juce::dontSendNotification);
    hint.setText (hoveredRegion >= 0 ? juce::String (eqRegions[hoveredRegion].name) + ": " + eqRegions[hoveredRegion].description
                  : proc.isEditingReferenceEq() ? "Editing matched EQ. Run Reference Match again to replace these adjustments."
                                             : "Drag a dot to shape the sound. Frequency regions are approximate.",
                  juce::dontSendNotification);
    if (current != lastValues) { lastValues = current; repaint(); }
}

CompressorCurve::CompressorCurve (TurdPolishAudioProcessor& processor) : proc (processor)
{
    setTitle ("Compressor input and output preview");
    setInterceptsMouseClicks (false, false);
    refresh();
    startTimerHz (20);
}

void CompressorCurve::timerCallback()
{
    if (isShowing())
        refresh();
}

float CompressorCurve::reductionAt (float input) const
{
    return params.compEnabled
        ? Compressor::targetReductionDb (input - params.compThresholdDb, 1.0f - 1.0f / params.compRatio,
                                          params.compKneeDb, params.compMaxReductionDb)
        : 0.0f;
}

void CompressorCurve::refresh()
{
    const auto next = proc.getDisplayedChainParams();
    if (hasParams && next.compEnabled == params.compEnabled
        && next.compThresholdDb == params.compThresholdDb && next.compRatio == params.compRatio
        && next.compKneeDb == params.compKneeDb && next.compMaxReductionDb == params.compMaxReductionDb
        && next.compMakeupDb == params.compMakeupDb)
        return;

    params = next;
    hasParams = true;
    const auto describeLevel = [this] (float input)
    {
        return juce::String (input, 1) + " dBFS in, "
             + juce::String (input - reductionAt (input) + makeupGain(), 1) + " dBFS out.";
    };
    setDescription (params.compEnabled ? "Steady levels with " + juce::String (makeupGain(), 1)
                       + " dB of makeup gain. Quiet example: " + describeLevel (params.compThresholdDb - 8.0f)
                       + " Loud example: " + describeLevel (params.compThresholdDb + 8.0f)
                                     : "The compressor is off, so the input level stays the same.");
    repaint();
}

void CompressorCurve::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds();
    const auto viewing = bounds.toFloat();
    g.setColour (kInset);
    g.fillRoundedRectangle (viewing.reduced (0.5f), 12.0f);
    g.setColour (kInsetBorder);
    g.drawRoundedRectangle (viewing.reduced (0.5f), 12.0f, 1.0f);

    auto content = bounds.reduced (14, 10);
    auto title = content.removeFromTop (22);
    g.setColour (kText);
    g.setFont (uiFont (13.5f, true));
    g.drawText ("What the compressor does", title, juce::Justification::centredLeft);
    g.setColour (kAccentLight);
    g.drawText (juce::String (params.compRatio, 1) + ":1", title, juce::Justification::centredRight);

    const juce::Colour outputColour (0xff62d9c2);
    constexpr float dashes[] { 4.0f, 4.0f };
    const float makeupDb = makeupGain();
    const bool showMakeup = makeupDb > 0.0f;
    auto legend = content.removeFromTop (19);
    const auto legendItem = [&] (const juce::String& text, int width, juce::Colour colour, bool dashed = false)
    {
        auto item = legend.removeFromLeft (width);
        const auto line = item.removeFromLeft (18);
        const juce::Line<float> key ((float) line.getX(), (float) line.getCentreY(),
                                     (float) line.getRight() - 3.0f, (float) line.getCentreY());
        g.setColour (colour);
        if (dashed) g.drawDashedLine (key, dashes, 2, 1.2f);
        else        g.drawLine (key, 2.0f);
        g.setColour (kTextDim);
        g.setFont (uiFont (11.0f));
        g.drawText (text, item, juce::Justification::centredLeft);
    };
    legendItem ("Original input", 100, kTextMuted, true);
    if (params.compEnabled)
        legendItem (showMakeup ? "Before makeup" : "Compressor output", 125, kAccentLight);
    if (showMakeup)
        legendItem ("Final output", 100, outputColour);

    auto example = content.removeFromRight (190).withTrimmedLeft (12);
    const auto drawExample = [&] (const juce::String& label, float input)
    {
        const float delta = makeupDb - reductionAt (input);
        g.setColour (kTextDim);
        g.setFont (uiFont (11.0f));
        g.drawText (label, example.removeFromTop (16), juce::Justification::centredLeft);
        g.setColour (showMakeup ? outputColour : kText);
        g.setFont (uiFont (15.0f, true));
        g.drawText (juce::String (input, 1) + " to " + juce::String (input + delta, 1) + " dBFS",
                    example.removeFromTop (23), juce::Justification::centredLeft);
        g.setColour (kTextSoft);
        g.setFont (uiFont (11.5f));
        const auto change = std::abs (delta) < 0.05f ? juce::String ("Same level as input")
            : juce::String (std::abs (delta), 1) + (delta > 0.0f ? " dB louder than input" : " dB quieter than input");
        g.drawText (change, example.removeFromTop (16), juce::Justification::centredLeft);
    };
    drawExample ("8 dB below the threshold", params.compThresholdDb - 8.0f);
    example.removeFromTop (6);
    drawExample ("8 dB above the threshold", params.compThresholdDb + 8.0f);
    g.setColour (kTextDim);
    g.setFont (uiFont (11.0f));
    const auto makeupLabel = params.compEnabled ? "Makeup adds " + juce::String (makeupDb, 1) + " dB"
                                                : juce::String ("Compressor is off");
    g.drawText (makeupLabel, example.removeFromTop (20), juce::Justification::centredLeft);
    g.drawText ("Steady levels, compressor only", example.removeFromTop (16), juce::Justification::centredLeft);

    content.removeFromRight (8);
    auto outputCaption = content.removeFromTop (17);
    auto inputCaption = content.removeFromBottom (18);
    content.removeFromBottom (15);
    content.removeFromLeft (26);
    content.removeFromRight (10);
    if (content.isEmpty()) return;

    g.setColour (kTextDim);
    g.drawText ("Output (dBFS)", outputCaption, juce::Justification::centredLeft);
    g.drawText ("Input (dBFS)", inputCaption, juce::Justification::centred);
    const auto plot = content.toFloat();
    const auto point = [plot] (float in, float out)
    {
        return juce::Point<float> { plot.getX() + (in + 72.0f) * plot.getWidth() / 84.0f,
                                    plot.getBottom() - (out + 72.0f) * plot.getHeight() / 108.0f };
    };

    for (const int tick : { -72, -48, -24, 0, 12 })
    {
        const auto p = point ((float) tick, 0.0f);
        const auto label = tick > 0 ? "+" + juce::String (tick) : juce::String (tick);
        g.setColour (kTrack);
        g.drawVerticalLine ((int) p.x, plot.getY(), plot.getBottom());
        g.setColour (kTextDim);
        g.drawText (label, (int) p.x - 12, (int) plot.getBottom() + 1, 24, 14,
                    juce::Justification::centred, false);
    }
    for (const int tick : { -72, -48, -24, 0, 24 })
    {
        const auto p = point (0.0f, (float) tick);
        g.setColour (kTrack);
        g.drawHorizontalLine ((int) p.y, plot.getX(), plot.getRight());
        g.setColour (kTextDim);
        g.drawText (tick > 0 ? "+" + juce::String (tick) : juce::String (tick),
                    (int) plot.getX() - 26, (int) p.y - 7, 22, 14, juce::Justification::centredRight, false);
    }

    g.setColour (kTextMuted);
    g.drawDashedLine ({ point (-72.0f, -72.0f), point (12.0f, 12.0f) }, dashes, 2, 1.3f);

    if (params.compEnabled)
    {
        const float thresholdX = point (params.compThresholdDb, 0.0f).x;
        g.setColour (kAccentLight.withAlpha (0.46f));
        g.drawDashedLine ({ thresholdX, plot.getY(), thresholdX, plot.getBottom() }, dashes, 2, 1.0f);
        g.setColour (kAccentLight);
        g.drawText ("Threshold", juce::roundToInt (thresholdX) - 30, (int) plot.getY(), 60, 14,
                    juce::Justification::centred, false);

        juce::Path response;
        juce::Path finalOutput;
        response.startNewSubPath (point (-72.0f, -72.0f));
        finalOutput.startNewSubPath (point (-72.0f, -72.0f + makeupDb));
        for (int step = 1; step <= 168; ++step)
        {
            const float input = -72.0f + (float) step * 0.5f;
            const float compressed = input - reductionAt (input);
            response.lineTo (point (input, compressed));
            finalOutput.lineTo (point (input, compressed + makeupDb));
        }
        g.setColour (kAccentLight);
        g.strokePath (response, juce::PathStrokeType (2.5f));
        if (showMakeup)
        {
            g.setColour (outputColour);
            g.strokePath (finalOutput, juce::PathStrokeType (2.5f));
        }
        for (const float offset : { -8.0f, 8.0f })
        {
            const float input = params.compThresholdDb + offset;
            const auto output = point (input, input - reductionAt (input) + makeupDb);
            g.drawLine ({ point (input, input), output }, 1.0f);
            g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre (output));
        }
    }
}

DeEsserCurve::DeEsserCurve (TurdPolishAudioProcessor& processor) : proc (processor)
{
    setComponentID ("deesser-response-curve");
    setTitle ("De-Esser dynamic attenuation curve");
    setInterceptsMouseClicks (false, false);
    refresh();
    startTimerHz (20);
}

void DeEsserCurve::timerCallback()
{
    if (isShowing())
        refresh();
}

void DeEsserCurve::refresh()
{
    const auto next = proc.getDisplayedChainParams();
    const float nextGr = juce::jmax (0.0f, proc.getDeEssGrDb());
    if (hasParams && next.deessEnabled == params.deessEnabled
        && std::abs (next.deessFreq - params.deessFreq) < 1.0f
        && std::abs (next.deessThresholdDb - params.deessThresholdDb) < 0.05f
        && std::abs (next.deessRatio - params.deessRatio) < 0.05f
        && std::abs (next.deessMaxReductionDb - params.deessMaxReductionDb) < 0.05f
        && std::abs (nextGr - liveGrDb) < 0.05f)
        return;
    params = next;
    liveGrDb = nextGr;
    hasParams = true;
    repaint();
}

void DeEsserCurve::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (kInset);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (kCardBorder);
    g.drawRoundedRectangle (b, 8.0f, 1.0f);

    g.setFont (uiFont (9.5f, true));
    g.setColour (kTextSoft);
    g.drawText ("SIBILANCE ATTENUATION", 10, 2, 210, 15, juce::Justification::centredLeft, false);
    g.setFont (numFont (9.5f, true));
    g.setColour (liveGrDb > 0.1f ? kAccent : kTextDim);
    g.drawText ("Live GR  " + juce::String (liveGrDb, 1) + " dB", getWidth() - 132, 2, 122, 15,
                juce::Justification::centredRight, false);

    const auto plot = juce::Rectangle<float> (b.getX() + 42.0f, b.getY() + 20.0f,
                                              b.getWidth() - 84.0f, 48.0f);
    if (plot.getWidth() < 20.0f || plot.getHeight() < 16.0f) return;

    const std::array<float, 6> frequencies { 2000, 4000, 6000, 8000, 10000, 12000 };
    const float logMin = std::log (frequencies.front()), logMax = std::log (frequencies.back());
    for (const float frequency : frequencies)
    {
        const float x = plot.getX() + plot.getWidth() * (std::log (frequency) - logMin) / (logMax - logMin);
        g.setColour (kCardBorder.withAlpha (0.45f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setFont (numFont (8.0f, false));
        g.setColour (kTextDim);
        g.drawText (juce::String ((int) (frequency / 1000.0f)), (int) x - 12, 72, 24, 14,
                    juce::Justification::centred, false);
    }
    const float zeroY = plot.getY();
    for (const float db : { 0.0f, -3.0f, -6.0f, -9.0f, -12.0f })
    {
        const float y = plot.getY() + (-db / 12.0f) * plot.getHeight();
        g.setColour (kCardBorder.withAlpha (db == 0.0f ? 0.72f : 0.45f));
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        if (db == 0.0f || db == -6.0f || db == -12.0f)
        {
            g.setColour (kTextDim);
            g.setFont (numFont (8.0f, false));
            g.drawText (juce::String ((int) db), 4, (int) y - 7, 34, 14,
                        juce::Justification::centredRight, false);
        }
    }
    const float maxRange = juce::jlimit (1.0f, 12.0f, params.deessMaxReductionDb);
    const float centerLog = std::log (juce::jlimit (2000.0f, 14000.0f, params.deessFreq));

    auto dipForX = [&] (float x, float depthDb)
    {
        const float t = juce::jlimit (0.0f, 1.0f, (x - plot.getX()) / plot.getWidth());
        const float fLog = logMin + t * (logMax - logMin);
        const float dist = (fLog - centerLog) / 0.36f;
        const float bell = std::exp (-0.5f * dist * dist);
        const float shelfBoost = fLog > centerLog ? 0.25f * (1.0f - bell) : 0.0f;
        const float db = -(depthDb * (bell + shelfBoost));
        return juce::jlimit (plot.getY() + 1.0f, plot.getBottom() - 1.0f,
                             zeroY + (-db / 12.0f) * (plot.getBottom() - zeroY - 1.0f));
    };

    const int steps = std::max (32, (int) plot.getWidth() / 2);
    juce::Path maxCurve, activeCurve, activeFill;
    // The active response follows measured gain reduction so the graph stays
    // truthful while idle and during no-input states.
    const float previewDip = params.deessEnabled
        ? juce::jlimit (0.0f, maxRange, liveGrDb)
        : 0.0f;

    for (int i = 0; i <= steps; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * (float) i / (float) steps;
        const float yMax = dipForX (x, params.deessEnabled ? maxRange : 0.0f);
        const float yAct = dipForX (x, previewDip);
        if (i == 0)
        {
            maxCurve.startNewSubPath (x, yMax);
            activeCurve.startNewSubPath (x, yAct);
            activeFill.startNewSubPath (x, zeroY);
            activeFill.lineTo (x, yAct);
        }
        else
        {
            maxCurve.lineTo (x, yMax);
            activeCurve.lineTo (x, yAct);
            activeFill.lineTo (x, yAct);
        }
    }
    activeFill.lineTo (plot.getRight(), zeroY);
    activeFill.closeSubPath();

    if (params.deessEnabled)
    {
        g.setColour (kAccent.withAlpha (0.14f));
        g.fillPath (activeFill);
        g.setColour (kAccent.withAlpha (0.38f));
        g.strokePath (maxCurve, juce::PathStrokeType (1.1f));
        g.setColour (kAccent);
        g.strokePath (activeCurve, juce::PathStrokeType (2.0f));
    }
    else
    {
        g.setColour (kTextMuted.withAlpha (0.6f));
        g.strokePath (activeCurve, juce::PathStrokeType (1.4f));
    }

    g.setFont (numFont (8.0f, false));
    g.setColour (kTextDim);
    g.drawText ("kHz", getWidth() - 30, 72, 25, 14, juce::Justification::centredRight, false);
}

ModulePanel::ModulePanel (TurdPolishAudioProcessor& proc, const juce::String& groupName,
                          const juce::String& desc)
    : group (groupName), description (desc)
{
    if (const char* id = enableParamForGroup (groupName))
    {
        enableParamId = id;
        hasEnable = true;
        enableButton.setButtonText ("Enabled");
        enableButton.setWantsKeyboardFocus (true);
        addAndMakeVisible (enableButton);
        enableAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            proc.getAPVTS(), enableParamId, enableButton);
        if (group == "Voice FX")
        {
            singingEnableButton.setButtonText ("Singing layer");
            singingEnableButton.setTooltip ("Add the singing saturation, doubling, and ducked delay. This can be used with Voice FX.");
            singingEnableButton.setWantsKeyboardFocus (true);
            addAndMakeVisible (singingEnableButton);
            singingEnableAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
                proc.getAPVTS(), pid::singingEnabled, singingEnableButton);
            enableButton.onClick = [&proc, this]
            {
                if (enableButton.getToggleState() && proc.getAPVTS().getRawParameterValue (pid::fxMode)->load() < .5f)
                    if (auto* mode = proc.getAPVTS().getParameter (pid::fxMode))
                        mode->setValueNotifyingHost (mode->convertTo0to1 (1));
            };
        }
    }

    if (group == "EQ")
    {
        visualEq = std::make_unique<VisualEq> (proc);
        addAndMakeVisible (*visualEq);
        return;
    }
    if (group == "Compressor")
    {
        compressorCurve = std::make_unique<CompressorCurve> (proc);
        addAndMakeVisible (*compressorCurve);
    }
    if (group == "De-Esser")
    {
        deEsserCurve = std::make_unique<DeEsserCurve> (proc);
        addAndMakeVisible (*deEsserCurve);
    }
    auto& apvts = proc.getAPVTS();
    for (const auto& pi : getParamTable())
    {
        if (group != pi.group) continue;
        if (std::strcmp (pi.id, pid::chainOrder) == 0) continue; // Legacy host automation remains supported.
        auto c = std::make_unique<Control>();

        c->label.setText (pi.name, juce::dontSendNotification);
        c->label.setFont (uiFont (11.5f, false));
        c->label.setColour (juce::Label::textColourId, kTextSoft);
        c->label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (c->label);

        const auto choices = choiceLabels (pi.id);
        if (! choices.isEmpty())
        {
            if (juce::String (pi.id) == pid::fxMode)
            {
                auto fxChoice = std::make_unique<FxChoiceBox>();
                fxChoice->onChoice = [&proc] (int id)
                {
                    if (auto* enabled = proc.getAPVTS().getParameter (pid::fxEnabled))
                    {
                        enabled->beginChangeGesture();
                        enabled->setValueNotifyingHost (id > 1 ? 1.0f : 0.0f);
                        enabled->endChangeGesture();
                    }
                };
                c->choice = std::move (fxChoice);
            }
            else c->choice = std::make_unique<juce::ComboBox>();
            c->choice->setWantsKeyboardFocus (true);
            c->choice->addItemList (choices, 1);
            addAndMakeVisible (*c->choice);
            c->choiceAttach = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, pi.id, *c->choice);
            controls.push_back (std::move (c));
            continue;
        }
        auto& s = c->slider;
        s.setSliderStyle (group == "Reverb" ? juce::Slider::LinearHorizontal
                                           : juce::Slider::RotaryHorizontalVerticalDrag);
        s.setColour (juce::Slider::trackColourId, kAccent);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 24);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                               juce::MathConstants<float>::pi * 2.75f, true);
        s.setColour (juce::Slider::rotarySliderFillColourId, kAccent);
        s.setColour (juce::Slider::rotarySliderOutlineColourId, kTrack);
        s.setColour (juce::Slider::thumbColourId, kText);
        s.setColour (juce::Slider::textBoxTextColourId, kText);
        s.setColour (juce::Slider::textBoxBackgroundColourId, kInset);
        s.setColour (juce::Slider::textBoxOutlineColourId, kInsetBorder);
        s.setColour (juce::Label::textColourId, kText);
        s.setDoubleClickReturnValue (true, pi.def);
        s.setWantsKeyboardFocus (true);
        if (group == "Compressor" && juce::String (pi.id) == pid::compRelease)
            s.setTooltip ("How quickly the compressor gives level back. Recovery slows automatically while the gate closes to reduce hiss between phrases.");

        juce::String suffix = pi.unit;
        if (suffix.isNotEmpty())
        {
            if (suffix[0] != ':') suffix = " " + suffix;
            s.setTextValueSuffix (suffix);
        }

        addAndMakeVisible (s);
        c->attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, pi.id, s);
        controls.push_back (std::move (c));
    }

    const int n = (int) controls.size();
    cols = n <= 4 ? std::max (1, n) : (n <= 8 ? 4 : 5);
}

void ModulePanel::resized()
{
    if (hasEnable)
        enableButton.setBounds (getWidth() - 18 - 104, 24, 104, 26);
    if (singingEnableAttach != nullptr)
        singingEnableButton.setBounds (getWidth() - 18 - 230, 24, 116, 26);

    if (visualEq)
    {
        visualEq->setBounds (12, 58, getWidth() - 24, getHeight() - 66);
        return;
    }
    const int n = (int) controls.size();
    if (n == 0) return;
    const int rows = (n + cols - 1) / cols;

    const int controlTop = group == "Pitch Correction" ? 118
        : (group == "De-Esser" ? 74 : 94);
    const int bottomTrim = group == "De-Esser" ? 8 : 24;
    auto area = getLocalBounds().withTrimmedTop (controlTop).withTrimmedBottom (bottomTrim).reduced (10, 0);
    if (compressorCurve)
    {
        compressorCurve->setBounds (area.removeFromTop (CompressorCurve::height).reduced (8, 0));
        area.removeFromTop (10);
    }
    juce::Rectangle<int> deEssBounds;
    if (deEsserCurve)
    {
        deEssBounds = area.removeFromTop (DeEsserCurve::height);
        area.removeFromTop (8);
    }
    const float cellW = std::min (area.getWidth() / (float) cols, 108.0f);
    const float gridW = cellW * (float) cols;
    const float left = area.getX() + (area.getWidth() - gridW) * 0.5f;
    const float cellH = std::min (area.getHeight() / (float) rows, 176.0f);
    const float labelH = 15.0f;
    const float gridTop = (float) area.getY();

    if (deEsserCurve)
    {
        deEsserCurve->setBounds (deEssBounds.withSizeKeepingCentre (DeEsserCurve::width,
                                                                     DeEsserCurve::height));
    }

    for (int i = 0; i < n; ++i)
    {
        const int col = i % cols, row = i / cols;
        const float x = left + (float) col * cellW;
        const float y = gridTop + (float) row * cellH;
        auto& c = *controls[(size_t) i];

        const int tbH = 24;
        const float knobH = 64.0f;
        const float labelGap = 5.0f;
        const float valueGap = 4.0f;
        const float blockH = knobH + labelGap + labelH + valueGap + (float) tbH;
        const float top = y + std::max (0.0f, (cellH - blockH) * 0.5f);

        if (c.choice)
        {
            c.label.setBounds (juce::Rectangle<float> (x + 2.0f, top, cellW - 4.0f, labelH).toNearestInt());
            c.choice->setBounds (juce::Rectangle<float> (x + 6.0f, top + labelH + 10, cellW - 12, 32).toNearestInt());
            continue;
        }
        const int tbW = 72;
        if (c.slider.getSliderStyle() != juce::Slider::RotaryHorizontalVerticalDrag)
        {
            c.label.setBounds (juce::Rectangle<float> (x + 2.0f, top, cellW - 4.0f, labelH).toNearestInt());
            c.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, tbW, tbH);
            c.slider.setBounds (juce::Rectangle<float> (x + 4.0f, top + labelH, cellW - 8.0f,
                                                        knobH + 4.0f + (float) tbH).toNearestInt());
            continue;
        }
        const int sliderY = juce::roundToInt (top);
        c.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, tbW, tbH);
        c.slider.setBounds (juce::roundToInt (x + 4.0f), sliderY,
                            juce::roundToInt (cellW - 8.0f), 112);
        c.label.setBounds (juce::roundToInt (x + 2.0f), sliderY + 69,
                           juce::roundToInt (cellW - 4.0f), 15);
        c.label.toFront (false);
    }
}

void ModulePanel::paint (juce::Graphics& g)
{
    CardComponent::paint (g);
    const int w = getWidth();

    g.setFont (groupFont());
    g.setColour (kTextDim);
    g.drawText ("PROCESSOR: " + group.toUpperCase(), 18, 10, w - 150, 14, juce::Justification::centredLeft, false);

    g.setFont (uiSemiBold (16.5f));
    g.setColour (kText);
    g.drawText (group, 18, 25, w - 150, 26, juce::Justification::centredLeft, false);

    if (group == "Pitch Correction")
    {
        const auto latency = juce::Rectangle<float> (18.0f, 88.0f, 112.0f, 20.0f);
        g.setColour (kAmberBg);
        g.fillRoundedRectangle (latency, 5.0f);
        g.setColour (kAmberBorder);
        g.drawRoundedRectangle (latency.reduced (0.5f), 5.0f, 1.0f);
        g.setColour (kAmber);
        g.setFont (numFont (9.5f, true));
        g.drawText ("+40 ms latency", latency.toNearestInt(), juce::Justification::centred, false);
    }

    if (visualEq) return;
    g.setFont (uiFont (11.5f, false));
    g.setColour (kTextDim);
    const bool compactDeEsserHeader = group == "De-Esser";
    g.drawFittedText (description, 18, compactDeEsserHeader ? 51 : 53, w - 36, compactDeEsserHeader ? 16 : 32,
                      juce::Justification::topLeft, 2);

    g.setColour (kCardBorder);
    g.fillRect (18, group == "Pitch Correction" ? 113 : (compactDeEsserHeader ? 70 : 88), w - 36, 1);

    if (group != "De-Esser")
    {
        g.setFont (uiFont (10.0f, false));
        g.setColour (kTextMuted);
        g.drawText ("Drag a dial vertically, use arrow keys, or type a value.",
                    18, getHeight() - 20, w - 36, 15, juce::Justification::centredLeft, false);
    }
}

//==============================================================================
void FooterBar::setTexts (const juce::String& leftText, const juce::String& rightText,
                          juce::Colour rightCol, bool takesCleared)
{
    if (leftText == left && rightText == right && rightCol == rightColour
        && takesCleared == calibrationTakesCleared)
        return;
    left = leftText;
    right = rightText;
    rightColour = rightCol;
    calibrationTakesCleared = takesCleared;
    repaint();
}

void FooterBar::paint (juce::Graphics& g)
{
    const int rightWidth = juce::jmin (440, juce::jmax (260, getWidth() / 2));
    const int availableLeft = juce::jmax (0, getWidth() - rightWidth - 36);
    const int warningWidth = calibrationTakesCleared ? 84 : 0;
    const int leftWidth = juce::jmax (0, availableLeft - (calibrationTakesCleared ? warningWidth + 8 : 0));
    g.setFont (uiFont (11.5f, false));
    g.setColour (kTextDim);
    g.drawFittedText (left, 14, 0, leftWidth, getHeight(),
                      juce::Justification::centredLeft, 1, 0.9f);
    if (calibrationTakesCleared)
    {
        const auto chip = juce::Rectangle<int> (14 + leftWidth + 8,
            (getHeight() - 18) / 2, warningWidth, 18);
        g.setColour (kAmberBg);
        g.fillRoundedRectangle (chip.toFloat(), 6.0f);
        g.setColour (kAmberBorder);
        g.drawRoundedRectangle (chip.toFloat().reduced (0.5f), 6.0f, 1.0f);
        g.setColour (kAmber);
        g.setFont (uiFont (10.0f, true));
        g.drawText ("Takes cleared", chip, juce::Justification::centred, false);
    }

    g.setFont (uiFont (11.5f, true));
    g.setColour (rightColour);
    g.drawFittedText (right, getWidth() - 14 - rightWidth, 0, rightWidth, getHeight(),
                      juce::Justification::centredRight, 1, 0.9f);
}

//==============================================================================
namespace
{
constexpr double kCalCountdownSeconds = 3.0;

const juce::String kSpeechScript =
    "\"Peter packed a crisp bag of popcorn, took the bright blue keys, and quickly called Kate. "
    "Six shiny seashells sit beside the steep creek. Bob picked plump berries, tapped the desk "
    "twice, and spoke clearly about the big broadcast.\"";
} // namespace

CalibrationModal::CalibrationModal (TurdPolishAudioProcessor& p)
    : proc (p)
{
    auto setupBtn = [this] (ConsoleButton& b, const juce::String& text, juce::Colour fill,
                            juce::Colour textCol, juce::Colour borderCol, std::function<void()> cb)
    {
        b.setButtonText (text);
        b.fill = fill;
        b.onFill = fill;
        b.border = borderCol;
        b.textColour = textCol;
        b.onTextColour = textCol;
        b.radius = 6.0f;
        b.fontSize = 13.0f;
        b.bold = true;
        b.onClick = std::move (cb);
        addAndMakeVisible (b);
    };

    setupBtn (readyButton, "Ready", kAccent, kDark, juce::Colour (0),
              [this] { if (onReady) onReady(); });
    readyButton.fontSize = 12.0f;
    setupBtn (skipButton, "Skip", kControl, kTextSoft, kCardBorder,
              [this] { if (onSkip) onSkip(); });
    skipButton.setComponentID ("calibration-skip");
    skipButton.fontSize = 12.0f;
    setupBtn (stopButton, "Stop & Use", kAmber, kDark, juce::Colour (0),
              [this] { if (onStop) onStop(); });
    stopButton.fontSize = 12.0f;
    setupBtn (cancelButton, "Cancel", juce::Colour (0), kTextDim, juce::Colour (0),
              [this] { if (onCancel) onCancel(); });
    cancelButton.bold = false;
    cancelButton.fontSize = 12.0f;

    setupBtn (closeButton, juce::String::fromUTF8 ("\xC3\x97"), juce::Colour (0), kTextDim, juce::Colour (0),
              [this]
              {
                  if (mode == Mode::complete)
                  {
                      if (onDone) onDone();
                      else if (onCancel) onCancel();
                  }
                  else if (onCancel) onCancel();
              });
    closeButton.setComponentID ("calibration-close");
    closeButton.setTitle ("Close calibration");
    closeButton.glyph = ConsoleButton::Glyph::close;

    setupBtn (changeMicButton, "Change mic", kControl, kTextSoft, kCardBorder,
              [this] { if (onChangeMic) onChangeMic (changeMicButton); });
    changeMicButton.setComponentID ("calibration-change-mic");
    changeMicButton.setTitle ("Change microphone");
    changeMicButton.setTooltip ("Choose a different microphone to calibrate.");
    changeMicButton.fontSize = 10.5f;
    changeMicButton.radius = 5.0f;

    setupBtn (doneButton, "Done", kAccent, kDark, juce::Colour (0),
              [this] { if (onDone) onDone(); });
    doneButton.setComponentID ("calibration-done");
    doneButton.setTitle ("Finish calibration");
    doneButton.fontSize = 13.0f;
    doneButton.bold = true;
    doneButton.radius = 6.0f;

    auto setupTakeButton = [&] (ConsoleButton& button, const juce::String& text, int action, bool primary)
    {
        setupBtn (button, text, primary ? kAccent : kControl,
                  primary ? kDark : kTextSoft, primary ? kAmberBorder : kCardBorder,
                  [this, action] { if (onTakeAction) onTakeAction (action); });
        button.fontSize = 10.5f;
        button.radius = 6.0f;
    };
    setupTakeButton (retakeNoiseButton, "Retake Noise", AnalyzerCard::retakeNoise, false);
    setupTakeButton (retakeSpeechButton, "Retake Speech", AnalyzerCard::retakeSpeech, false);
    setupTakeButton (captureLoudButton, "Capture Loud", AnalyzerCard::captureLoud, false);
    setupTakeButton (skipLoudButton, "Skip Loud / Analyze", AnalyzerCard::skipLoud, true);

    setVisible (false);
    setInterceptsMouseClicks (true, true);
}

void CalibrationModal::setMicrophoneInfo (const juce::String& micName, bool allowChange)
{
    const bool prevBar = (mode == Mode::prep && take == CalibrationTake::noise && activeMicName.isNotEmpty());
    if (activeMicName == micName && canChangeMic == allowChange)
        return;
    activeMicName = micName;
    canChangeMic = allowChange;
    const bool showBar = (mode == Mode::prep && take == CalibrationTake::noise && activeMicName.isNotEmpty());
    changeMicButton.setVisible (showBar && canChangeMic);
    if (prevBar != showBar)
        resized();
    repaint();
}

void CalibrationModal::setCompletionInfo (const juce::String& subtitle, double remainingSeconds, double totalSeconds)
{
    completionSubtitle = subtitle;
    completeRemainingSec = std::max (0.0, remainingSeconds);
    completeTotalSec = std::max (0.1, totalSeconds);
    if (mode == Mode::complete)
        repaint();
}

void CalibrationModal::setState (Mode newMode,
                                 CalibrationTake newTake,
                                 int countdownRemaining,
                                 float recordProgress,
                                 int targetSeconds,
                                 const juce::String& errorText,
                                 bool canSkip,
                                 bool isRecalibrate)
{
    const bool modeChanged = (newMode != mode);
    const bool takeChanged = (newTake != take);
    const bool wasHidden = (mode == Mode::hidden);
    mode = newMode;
    take = newTake;
    countdown = countdownRemaining;
    progress = recordProgress;
    targetSecs = std::max (1, targetSeconds);
    error = errorText;
    skipAllowed = canSkip;
    recalibrate = isRecalibrate;

    if (mode == Mode::hidden)
    {
        setVisible (false);
        return;
    }
    if (wasHidden)
        setVisible (true);
    if (modeChanged && (mode == Mode::analyzing || mode == Mode::complete))
        animStartMs = juce::Time::getMillisecondCounterHiRes();

    readyButton.setVisible (mode == Mode::prep);
    skipButton.setVisible (mode == Mode::prep || mode == Mode::countdown);
    skipButton.setEnabled (skipAllowed);
    skipButton.setButtonText (take == CalibrationTake::loud ? "Skip"
                              : (skipAllowed ? "Skip (keep)" : "Skip"));
    skipButton.setTooltip (take == CalibrationTake::loud
                               ? "Skip the optional loud take and analyze now."
                               : (skipAllowed ? "Keep your existing take and continue."
                                              : "Required for your first calibration."));
    stopButton.setButtonText ("Done (Finish Take)");
    stopButton.setVisible (mode == Mode::recording);
    cancelButton.setVisible (mode == Mode::prep || mode == Mode::countdown || mode == Mode::recording);
    cancelButton.setEnabled (mode != Mode::recording || take != CalibrationTake::speech);
    cancelButton.setButtonText (mode == Mode::recording ? "Stop & Use" : "Cancel");
    cancelButton.onClick = [this]
    {
        if (mode == Mode::recording)
        {
            if (onStop) onStop();
        }
        else if (onCancel) onCancel();
    };
    if (mode == Mode::recording)
    {
        skipButton.setButtonText ("Skip Take");
        skipButton.setTooltip (skipAllowed ? "Keep your previous take and continue."
                                           : "Record this required take before continuing.");
        cancelButton.fill = kControl;
        cancelButton.onFill = kControl.brighter (0.08f);
        cancelButton.border = kCardBorder;
        cancelButton.textColour = cancelButton.isEnabled() ? kTextSoft : kTextMuted;
        cancelButton.onTextColour = kText;
        cancelButton.radius = 6.0f;
        cancelButton.bold = true;
        cancelButton.fontSize = 11.0f;
    }
    else
    {
        cancelButton.fill = juce::Colours::transparentBlack;
        cancelButton.onFill = juce::Colours::transparentBlack;
        cancelButton.border = juce::Colours::transparentBlack;
        cancelButton.textColour = kTextDim;
        cancelButton.onTextColour = kText;
        cancelButton.bold = false;
        cancelButton.fontSize = 12.0f;
    }
    const bool showMicBar = (mode == Mode::prep && take == CalibrationTake::noise && activeMicName.isNotEmpty());
    skipButton.setVisible (mode == Mode::prep || mode == Mode::countdown || mode == Mode::recording);
    changeMicButton.setVisible (showMicBar && canChangeMic);
    doneButton.setVisible (mode == Mode::complete);
    closeButton.setVisible (mode != Mode::hidden && mode != Mode::analyzing);
    for (auto* button : { &retakeNoiseButton, &retakeSpeechButton, &captureLoudButton, &skipLoudButton })
    {
        button->setVisible (mode == Mode::takeManagement || mode == Mode::recording);
        button->setEnabled (mode == Mode::takeManagement);
    }
    if (mode == Mode::takeManagement || mode == Mode::recording)
    {
        captureLoudButton.setButtonText (proc.hasCalibrationTake (CalibrationTake::loud) ? "Retake Loud" : "Capture Loud");
        skipLoudButton.setButtonText (proc.hasCalibrationTake (CalibrationTake::loud)
            ? "Analyze With Loud" : "Skip Loud / Analyze");
    }

    if (modeChanged || takeChanged || wasHidden)
        resized();
    repaint();
}

void CalibrationModal::resized()
{
    const bool showMicBar = (mode == Mode::prep && take == CalibrationTake::noise && activeMicName.isNotEmpty());
    const int maxW = std::max (420, getWidth() - 48);
    const int cardW = std::min (740, maxW);
    const int maxH = std::max (360, getHeight() - 32);
    const int targetH = mode == Mode::analyzing ? 410
        : (mode == Mode::complete ? 430
        : (mode == Mode::takeManagement ? 446
        : (mode == Mode::recording ? 584 : (showMicBar ? 570 : 536))));
    const int cardH = std::min (targetH, maxH);
    cardBounds = juce::Rectangle<int> ((getWidth() - cardW) / 2,
                                       (getHeight() - cardH) / 2 + 11,
                                       cardW, cardH);

    closeButton.setBounds (cardBounds.getRight() - 44, cardBounds.getY() + 14, 30, 30);
    if (mode == Mode::complete)
    {
        doneButton.setBounds (cardBounds.getCentreX() - 78, cardBounds.getBottom() - 80, 156, 36);
        return;
    }
    if (showMicBar)
        changeMicButton.setBounds (cardBounds.getRight() - 24 - 102, cardBounds.getY() + 149, 96, 22);

    const int footerH = 28;
    const int primaryBtnH = 36;
    const int takeBtnH = 24;
    const int takeBtnY = cardBounds.getBottom() - footerH - 30 - takeBtnH;
    const int primaryBtnY = mode == Mode::recording ? takeBtnY - 78
        : cardBounds.getBottom() - footerH - 14 - primaryBtnH;

    if (mode == Mode::takeManagement)
    {
        const int actionGap = 8;
        const int actionW = (cardBounds.getWidth() - 48 - actionGap * 3) / 4;
        int actionX = cardBounds.getX() + 24;
        for (auto* button : { &retakeNoiseButton, &retakeSpeechButton, &captureLoudButton, &skipLoudButton })
        {
            button->setBounds (actionX, takeBtnY, actionW, takeBtnH);
            actionX += actionW + actionGap;
        }
    }
    else if (mode == Mode::prep)
    {
        cancelButton.setBounds (cardBounds.getX() + 24, primaryBtnY, 96, primaryBtnH);
        const int skipW = skipAllowed && take != CalibrationTake::loud ? 132 : 96;
        const int readyW = 152;
        const int totalW = readyW + 10 + skipW;
        const int startX = cardBounds.getCentreX() - totalW / 2;
        readyButton.setBounds (startX, primaryBtnY, readyW, primaryBtnH);
        skipButton.setBounds (startX + readyW + 10, primaryBtnY, skipW, primaryBtnH);
    }
    else if (mode == Mode::countdown)
    {
        cancelButton.setBounds (cardBounds.getX() + 24, primaryBtnY, 96, primaryBtnH);
        const int skipW = skipAllowed && take != CalibrationTake::loud ? 132 : 96;
        skipButton.setBounds (cardBounds.getCentreX() - skipW / 2, primaryBtnY, skipW, primaryBtnH);
    }
    else if (mode == Mode::recording)
    {
        const int actionGap = 8;
        const int stopW = 136, doneW = 168, skipW = 96;
        const int totalW = stopW + doneW + skipW + actionGap * 2;
        const int actionX = cardBounds.getCentreX() - totalW / 2;
        cancelButton.setBounds (actionX, primaryBtnY, stopW, primaryBtnH);
        stopButton.setBounds (actionX + stopW + actionGap, primaryBtnY, doneW, primaryBtnH);
        skipButton.setBounds (actionX + stopW + actionGap + doneW + actionGap, primaryBtnY, skipW, primaryBtnH);
        const int takeGap = 8;
        const int takeW = (cardBounds.getWidth() - 48 - takeGap * 3) / 4;
        int takeX = cardBounds.getX() + 24;
        for (auto* button : { &retakeNoiseButton, &retakeSpeechButton, &captureLoudButton, &skipLoudButton })
        {
            button->setBounds (takeX, takeBtnY, takeW, takeBtnH);
            takeX += takeW + takeGap;
        }
    }
}

void CalibrationModal::paint (juce::Graphics& g)
{
    if (mode == Mode::hidden)
        return;

    // Dim backdrop blocking interaction with the controls behind the wizard.
    g.fillAll (juce::Colour (0xC70B0C0F));

    const auto card = cardBounds.toFloat();
    g.setColour (kCard);
    g.fillRoundedRectangle (card, 12.0f);
    g.setColour (kCardBorder);
    g.drawRoundedRectangle (card.reduced (0.5f), 12.0f, 1.0f);

    const int padX = 24;
    const int x = cardBounds.getX() + padX;
    const int w = cardBounds.getWidth() - padX * 2;
    int y = cardBounds.getY() + 20;

    if (mode == Mode::complete)
    {
        const double elapsed = std::max (0.0, (juce::Time::getMillisecondCounterHiRes() - animStartMs) * 0.001);
        const auto easeOutCubic = [] (float t)
        {
            const float c = juce::jlimit (0.0f, 1.0f, t);
            const float inv = 1.0f - c;
            return 1.0f - inv * inv * inv;
        };
        const auto easeOutBack = [] (float t)
        {
            const float c = juce::jlimit (0.0f, 1.0f, t);
            constexpr float c1 = 1.70158f;
            constexpr float c3 = c1 + 1.0f;
            const float m = c - 1.0f;
            return 1.0f + c3 * m * m * m + c1 * m * m;
        };
        const float cx = card.getCentreX();
        const float cy = (float) cardBounds.getY() + 102.0f;
        const float remainFrac = juce::jlimit (0.0f, 1.0f,
            (float) (completeRemainingSec / std::max (0.1, completeTotalSec)));

        // Smooth stage envelope colors: amber (mic) -> emerald (check) -> warm amber/emerald (wink face).
        const float checkBlend = easeOutCubic ((float) ((elapsed - 1.05) / 0.35));
        const float faceBlend  = easeOutCubic ((float) ((elapsed - 2.45) / 0.35));
        const juce::Colour stageColour = kAccent.interpolatedWith (kStatusOk, checkBlend)
                                                .interpolatedWith (kAccentLight, faceBlend * 0.35f);

        const float pulse = 0.5f + 0.5f * (float) std::sin (elapsed * 3.0);
        g.setColour (stageColour.withAlpha (0.08f + 0.07f * pulse));
        g.fillEllipse (cx - 56.0f - pulse * 7.0f, cy - 56.0f - pulse * 7.0f,
                       112.0f + pulse * 14.0f, 112.0f + pulse * 14.0f);
        g.setColour (kInset);
        g.fillEllipse (cx - 44.0f, cy - 44.0f, 88.0f, 88.0f);
        g.setColour (stageColour.withAlpha (0.28f));
        g.drawEllipse (cx - 44.0f, cy - 44.0f, 88.0f, 88.0f, 2.5f);

        // Perimeter countdown arc around the badge.
        if (remainFrac > 0.001f)
        {
            juce::Path arc;
            arc.addCentredArc (cx, cy, 44.0f, 44.0f, 0.0f,
                               0.0f, remainFrac * juce::MathConstants<float>::twoPi, true);
            g.setColour (stageColour);
            g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Stage 1 (0.0s - 1.25s): Studio microphone with soft sound waves.
        if (elapsed < 1.32)
        {
            const float enter = easeOutBack ((float) (elapsed / 0.38));
            const float exitT = juce::jlimit (0.0f, 1.0f, (float) ((elapsed - 0.96) / 0.30));
            const float scale = std::max (0.01f, enter * (1.0f - 0.78f * exitT));
            const float alpha = juce::jlimit (0.0f, 1.0f, (float) (elapsed / 0.16)) * (1.0f - exitT);

            juce::Graphics::ScopedSaveState ss (g);
            g.addTransform (juce::AffineTransform::scale (scale, scale, cx, cy));
            g.setColour (kAccent.withAlpha (alpha));
            g.fillRoundedRectangle (cx - 7.5f, cy - 19.0f, 15.0f, 23.0f, 7.5f);

            juce::Path cradle;
            cradle.addCentredArc (cx, cy - 2.0f, 13.5f, 13.0f, 0.0f,
                                  juce::MathConstants<float>::pi * 0.5f,
                                  juce::MathConstants<float>::pi * 1.5f, true);
            g.strokePath (cradle, juce::PathStrokeType (2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.drawLine (cx, cy + 11.0f, cx, cy + 20.5f, 2.8f);
            g.drawLine (cx - 9.0f, cy + 20.5f, cx + 9.0f, cy + 20.5f, 2.8f);

            const float waveAlpha = alpha * (0.35f + 0.35f * (float) std::sin (elapsed * 9.0));
            g.setColour (kAccentLight.withAlpha (waveAlpha));
            juce::Path lw, rw;
            lw.addCentredArc (cx - 11.0f, cy - 6.0f, 10.0f, 11.0f, 0.0f, -juce::MathConstants<float>::pi * 0.75f,
                              -juce::MathConstants<float>::pi * 0.25f, true);
            rw.addCentredArc (cx + 11.0f, cy - 6.0f, 10.0f, 11.0f, 0.0f, juce::MathConstants<float>::pi * 0.25f,
                              juce::MathConstants<float>::pi * 0.75f, true);
            g.strokePath (lw, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.strokePath (rw, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Stage 2 (1.12s - 2.72s): Crisp stroke-drawn checkmark.
        if (elapsed >= 1.12 && elapsed < 2.75)
        {
            const float drawProg = easeOutCubic ((float) ((elapsed - 1.12) / 0.44));
            const float popScale = 0.86f + 0.14f * easeOutBack ((float) ((elapsed - 1.12) / 0.42));
            const float exitT = juce::jlimit (0.0f, 1.0f, (float) ((elapsed - 2.38) / 0.32));
            const float scale = std::max (0.01f, popScale * (1.0f - 0.72f * exitT));
            const float alpha = 1.0f - exitT;

            juce::Graphics::ScopedSaveState ss (g);
            g.addTransform (juce::AffineTransform::scale (scale, scale, cx, cy));
            juce::Path fullCheck;
            fullCheck.startNewSubPath (cx - 18.0f, cy + 1.0f);
            fullCheck.lineTo (cx - 4.5f, cy + 14.5f);
            fullCheck.lineTo (cx + 19.5f, cy - 12.5f);

            juce::Path partialCheck;
            const float seg1 = std::hypot (13.5f, 13.5f);
            const float seg2 = std::hypot (24.0f, 27.0f);
            const float totalLen = seg1 + seg2;
            const float curLen = drawProg * totalLen;
            partialCheck.startNewSubPath (cx - 18.0f, cy + 1.0f);
            if (curLen <= seg1)
            {
                const float f = curLen / seg1;
                partialCheck.lineTo (cx - 18.0f + 13.5f * f, cy + 1.0f + 13.5f * f);
            }
            else
            {
                partialCheck.lineTo (cx - 4.5f, cy + 14.5f);
                const float f = juce::jlimit (0.0f, 1.0f, (curLen - seg1) / seg2);
                partialCheck.lineTo (cx - 4.5f + 24.0f * f, cy + 14.5f - 27.0f * f);
            }
            g.setColour (kStatusOk.withAlpha (alpha));
            g.strokePath (partialCheck, juce::PathStrokeType (5.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Stage 3 (2.52s - end): Friendly winking face with warm smile.
        if (elapsed >= 2.52)
        {
            const float enter = easeOutBack ((float) ((elapsed - 2.52) / 0.42));
            const float alpha = juce::jlimit (0.0f, 1.0f, (float) ((elapsed - 2.52) / 0.25));
            const float bobY = (float) std::sin ((elapsed - 2.52) * 2.4) * 2.0f;
            const float fcy = cy + bobY;
            const float winkT = easeOutCubic ((float) ((elapsed - 3.12) / 0.26));

            juce::Graphics::ScopedSaveState ss (g);
            g.addTransform (juce::AffineTransform::scale (enter, enter, cx, fcy));

            // Face outline.
            g.setColour (kAccentLight.withAlpha (alpha));
            g.drawEllipse (cx - 26.0f, fcy - 26.0f, 52.0f, 52.0f, 3.0f);

            // Subtle warm cheek glow once the wink lands.
            if (winkT > 0.05f)
            {
                g.setColour (kAccent.withAlpha (0.28f * alpha * winkT));
                g.fillEllipse (cx - 21.0f, fcy + 2.0f, 9.0f, 5.5f);
                g.fillEllipse (cx + 12.0f, fcy + 2.0f, 9.0f, 5.5f);
            }

            // Left eye (always open dot).
            g.setColour (kAccentLight.withAlpha (alpha));
            g.fillEllipse (cx - 14.0f, fcy - 10.5f, 7.0f, 7.0f);

            // Right eye smoothly morphs from open dot into a cheerful curved wink arc.
            if (winkT < 0.99f)
            {
                const float eyeH = std::max (1.2f, 7.0f * (1.0f - winkT));
                g.setColour (kAccentLight.withAlpha (alpha * (1.0f - winkT)));
                g.fillEllipse (cx + 7.0f, fcy - 7.0f - eyeH * 0.5f, 7.0f, eyeH);
            }
            if (winkT > 0.05f)
            {
                juce::Path wink;
                wink.startNewSubPath (cx + 5.5f, fcy - 6.0f);
                wink.quadraticTo (cx + 10.5f, fcy - 11.5f, cx + 15.5f, fcy - 6.0f);
                g.setColour (kAccentLight.withAlpha (alpha * winkT));
                g.strokePath (wink, juce::PathStrokeType (2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }

            // Smile arc.
            juce::Path smile;
            smile.startNewSubPath (cx - 13.0f, fcy + 5.5f);
            smile.quadraticTo (cx, fcy + 19.0f, cx + 13.0f, fcy + 5.5f);
            g.setColour (kAccentLight.withAlpha (alpha));
            g.strokePath (smile, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        g.setFont (uiFont (28.0f, true));
        g.setColour (kText);
        g.drawFittedText ("Your radio voice is ready.", x, cardBounds.getY() + 174, w, 40,
                          juce::Justification::centred, 2);

        g.setFont (uiFont (12.5f, false));
        g.setColour (kTextSoft);
        g.drawFittedText (completionSubtitle.isNotEmpty()
                              ? completionSubtitle
                              : juce::String ("Calibration saved. Try Before/After to hear the difference."),
                          x + 28, cardBounds.getY() + 220, w - 56, 54,
                          juce::Justification::centredTop, 3);

        const int secsLeft = std::max (1, (int) std::ceil (completeRemainingSec));
        g.setFont (uiFont (10.5f, false));
        g.setColour (kTextDim);
        g.drawText ("Closing automatically in " + juce::String (secsLeft) + "s",
                    x, cardBounds.getY() + 286, w, 20, juce::Justification::centred, false);

        const auto bar = juce::Rectangle<float> ((float) x + 80.0f, (float) cardBounds.getBottom() - 26.0f,
                                                 (float) w - 160.0f, 5.0f);
        g.setColour (kTrack);
        g.fillRoundedRectangle (bar, 2.5f);
        if (remainFrac > 0.001f)
        {
            g.setColour (stageColour);
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * remainFrac), 2.5f);
        }
        return;
    }

    if (mode == Mode::analyzing)
    {
        const double elapsedSec = (juce::Time::getMillisecondCounterHiRes() - animStartMs) * 0.001;
        const float cx = card.getCentreX();
        const float cy = (float) cardBounds.getY() + 108.0f;

        // Soft pulsing halo.
        const float pulse = 0.5f + 0.5f * (float) std::sin (elapsedSec * 3.2);
        g.setColour (kAccent.withAlpha (0.08f + 0.08f * pulse));
        g.fillEllipse (cx - 54.0f - pulse * 8.0f, cy - 54.0f - pulse * 8.0f,
                       108.0f + pulse * 16.0f, 108.0f + pulse * 16.0f);
        g.setColour (kAccentFill);
        g.fillEllipse (cx - 42.0f, cy - 42.0f, 84.0f, 84.0f);
        g.setColour (kAccentDeep);
        g.drawEllipse (cx - 42.0f, cy - 42.0f, 84.0f, 84.0f, 2.0f);

        // Animated equalizer bars inside the circle.
        static const float phases[] = { 0.0f, 1.1f, 2.3f, 3.4f, 4.5f };
        g.setColour (kAccent);
        for (int i = 0; i < 5; ++i)
        {
            const float wave = 0.35f + 0.65f * (0.5f + 0.5f * (float) std::sin (elapsedSec * 5.0 + phases[i]));
            const float bh = 12.0f + wave * 34.0f;
            const float bx = cx - 18.0f + (float) i * 9.0f;
            g.drawLine (bx, cy - bh * 0.5f, bx, cy + bh * 0.5f, 4.0f);
        }

        g.setFont (uiFont (30.0f, true));
        g.setColour (kText);
        g.drawFittedText ("Making your microphone sound dreamy...", x, cardBounds.getY() + 178, w, 78,
                          juce::Justification::centred, 2);

        g.setFont (uiFont (12.0f, false));
        g.setColour (kTextDim);
        const juce::String sub = recalibrate
            ? "Re-fitting your chain from stored takes and re-applying Reference Match..."
            : "Measuring your noise floor, shaping EQ, taming sibilance, and dialing in dynamics.";
        g.drawFittedText (sub, x + 12, cardBounds.getY() + 266, w - 24, 72,
                          juce::Justification::centredTop, 2);

        // Subtle sweeping progress bar.
        const auto bar = juce::Rectangle<float> ((float) x + 64.0f, (float) cardBounds.getBottom() - 42.0f,
                                                 (float) w - 128.0f, 6.0f);
        g.setColour (kTrack);
        g.fillRoundedRectangle (bar, 3.0f);
        const float sweep = (float) std::fmod (elapsedSec * 0.55, 1.0);
        const float segW = bar.getWidth() * 0.34f;
        const float segX = bar.getX() + (bar.getWidth() - segW) * (0.5f - 0.5f * std::cos (sweep * juce::MathConstants<float>::twoPi));
        g.setColour (kAccent);
        g.fillRoundedRectangle (bar.withX (segX).withWidth (segW), 3.0f);
        return;
    }

    // Header badge + eyebrow + heading.
    const int activeStep = mode == Mode::takeManagement ? 2 : (int) take;
    const juce::String stepName = mode == Mode::takeManagement ? "Review Calibration Takes"
        : take == CalibrationTake::noise ? "Record Room Noise"
        : take == CalibrationTake::speech ? "Record Normal Speech" : "Record Loud Take";
    {
        const auto badge = juce::Rectangle<float> ((float) x, (float) y + 2.0f, 34.0f, 34.0f);
        g.setColour (kAmberBg);
        g.fillRoundedRectangle (badge, 8.0f);
        g.setColour (kAmberBorder);
        g.drawRoundedRectangle (badge.reduced (0.5f), 8.0f, 1.0f);
        const float mx = badge.getCentreX(), my = badge.getCentreY();
        g.setColour (kAccent);
        g.drawRoundedRectangle (mx - 3.6f, my - 7.0f, 7.2f, 10.5f, 3.4f, 1.5f);
        g.drawLine (mx - 6.0f, my + 0.5f, mx - 6.0f, my + 2.5f, 1.3f);
        g.drawLine (mx + 6.0f, my + 0.5f, mx + 6.0f, my + 2.5f, 1.3f);
        g.drawLine (mx - 6.0f, my + 2.5f, mx + 6.0f, my + 2.5f, 1.3f);
        g.drawLine (mx, my + 2.5f, mx, my + 6.5f, 1.3f);
        g.drawLine (mx - 3.5f, my + 6.5f, mx + 3.5f, my + 6.5f, 1.3f);
    }
    g.setFont (groupFont());
    g.setColour (kAmber);
    g.drawText ("GUIDED CALIBRATION" + kDot + "STEP " + juce::String (activeStep + 1) + " OF 3",
                x + 44, y + 1, w - 92, 13, juce::Justification::centredLeft, false);
    g.setFont (uiSemiBold (19.0f));
    g.setColour (kText);
    g.drawText (stepName, x + 44, y + 14, w - 92, 26, juce::Justification::centredLeft, false);
    y += 52;

    // 3-tab stepper with status suffixes.
    const juce::String tabBase[] { "1. Room Noise", "2. Normal Speech", "3. Loud Take" };
    constexpr int tabGap = 8, tabH = 30;
    const int tabW = (w - tabGap * 2) / 3;
    int tabX = x;
    for (int i = 0; i < 3; ++i)
    {
        const auto tab = juce::Rectangle<float> ((float) tabX, (float) y, (float) tabW, (float) tabH);
        const bool passed = (mode == Mode::takeManagement && i < 2)
                         || (mode != Mode::takeManagement && i < activeStep);
        const bool active = i == activeStep;
        g.setColour (active ? kAmberBg : passed ? juce::Colour (0x294E9F72) : kControl);
        g.fillRoundedRectangle (tab, 6.0f);
        g.setColour (active ? kAccent : passed ? kStatusOk.withAlpha (0.55f) : kCardBorder);
        g.drawRoundedRectangle (tab.reduced (0.5f), 6.0f, 1.0f);
        g.setFont (uiFont (10.0f, active || passed));
        g.setColour (active ? kAmber : passed ? kStatusOk : kTextDim);
        const juce::String tabText = passed
            ? juce::String::fromUTF8 ("\xE2\x9C\x93 ") + tabBase[i] + " (Passed)"
            : active ? tabBase[i] + " (Active)"
                     : tabBase[i] + (i == 2 ? " (Optional)" : "");
        g.drawFittedText (tabText, tab.toNearestInt().reduced (6, 0), juce::Justification::centred, 1);
        tabX += tabW + tabGap;
    }
    y += tabH + 16;

    // Instruction line.
    const juce::String instruction = mode == Mode::takeManagement
        ? "Noise and speech takes are stored in RAM. Retake any single take, or capture the optional loud take and analyze."
        : take == CalibrationTake::noise
            ? "Stay quiet with the microphone at its normal position and gain. Keyboard and mouse clicks are fine."
        : take == CalibrationTake::speech
            ? "Read the prompt below at your normal speaking volume and distance (15-30 cm from the mic):"
            : "Same mic distance as Step 2. Shout, cheer, or laugh" + kDash + "used only to fit compressor & limiter:";
    g.setFont (uiFont (11.5f, false));
    g.setColour (kTextSoft);
    g.drawFittedText (instruction, x, y, w, 24, juce::Justification::centredLeft, 2);
    y += 28;

    const bool showMicBar = (mode == Mode::prep && take == CalibrationTake::noise && activeMicName.isNotEmpty());
    if (showMicBar)
    {
        const auto micBar = juce::Rectangle<float> ((float) x, (float) y, (float) w, 28.0f);
        g.setColour (kInset);
        g.fillRoundedRectangle (micBar, 6.0f);
        g.setColour (kAmberBorder.withAlpha (0.65f));
        g.drawRoundedRectangle (micBar.reduced (0.5f), 6.0f, 1.0f);
        g.setFont (capsFont (8.0f));
        g.setColour (kAmber);
        g.drawText ("MICROPHONE", x + 12, y, 78, 28, juce::Justification::centredLeft, false);
        g.setFont (uiFont (11.5f, true));
        g.setColour (kText);
        const int nameRightPad = canChangeMic ? 114 : 12;
        g.drawFittedText (activeMicName, x + 94, y, w - 94 - nameRightPad, 28,
                          juce::Justification::centredLeft, 1, 0.9f);
        y += 34;
    }

    const auto fmtClock = [] (double sec)
    {
        const int s = juce::jmax (0, (int) std::floor (sec));
        return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
    };

    // Footer telemetry strip (always at bottom of card).
    const int footerH = 28;
    const auto footerRect = juce::Rectangle<int> (cardBounds.getX(), cardBounds.getBottom() - footerH,
                                                  cardBounds.getWidth(), footerH);
    g.setColour (juce::Colour::fromRGB (0x15, 0x18, 0x1e));
    g.fillRect (footerRect.withTrimmedTop (1));
    g.setColour (kCardBorder);
    g.drawHorizontalLine (footerRect.getY(), (float) footerRect.getX(), (float) footerRect.getRight());
    {
        const auto result = proc.getLatestResult();
        const bool hasMeasured = result != nullptr && result->valid && result->hasMeasuredLevels;
        const float liveDb = proc.getInputLevelDb();
        const bool silent = proc.isInputSilent();
        const bool nearClip = liveDb >= -1.0f;
        const juce::String noiseTxt = hasMeasured ? juce::String (result->noiseFloorDb, 1) + " dBFS" : "Pending";
        const juce::String peakTxt = hasMeasured ? juce::String (result->speechLevelDb, 1) + " dBFS"
            : (! silent ? juce::String (liveDb, 1) + " dBFS" : juce::String::fromUTF8 ("\xE2\x80\x94"));
        const juce::String snrTxt = hasMeasured ? juce::String (result->snrDb, 1) + " dB" : "Pending";
        const juce::String statusTxt = nearClip ? "Near clipping" + kDash + "check gain"
            : silent ? "Waiting for microphone signal"
                     : "Stable signal, no clipping detected";
        const auto statusCol = nearClip ? kStatusWarn : silent ? kAmber : kStatusOk;
        g.setFont (numFont (9.0f, false));
        g.setColour (kTextSoft);
        const auto telemetry = "Measured Noise: " + noiseTxt + kDot + "Speech: " + peakTxt
                             + kDot + "Calibration SNR: " + snrTxt;
        g.drawFittedText (telemetry, footerRect.reduced (20, 0).withTrimmedRight (220),
                          juce::Justification::centredLeft, 1);
        const float dotX = (float) footerRect.getRight() - 216.0f;
        g.setColour (statusCol);
        g.fillEllipse (dotX, (float) footerRect.getCentreY() - 3.5f, 7.0f, 7.0f);
        g.setFont (uiFont (9.5f, false));
        g.drawFittedText ("Status: " + statusTxt,
                          footerRect.withLeft ((int) dotX + 12).withTrimmedRight (16),
                          juce::Justification::centredLeft, 1);
    }

    const int takeRowButtonY = cardBounds.getBottom() - footerH - 30 - 24;
    const int primaryActionY = takeRowButtonY - 78;
    const int bodyBottom = mode == Mode::recording ? primaryActionY - 10
        : cardBounds.getBottom() - footerH - 58;

    if (mode == Mode::recording || mode == Mode::takeManagement)
    {
        const auto row = juce::Rectangle<float> ((float) x, (float) takeRowButtonY - 26.0f,
                                                 (float) w, 60.0f);
        g.setColour (kInset);
        g.fillRoundedRectangle (row, 8.0f);
        g.setColour (kInsetBorder);
        g.drawRoundedRectangle (row.reduced (0.5f), 8.0f, 1.0f);
        g.setFont (capsFont (8.0f));
        g.setColour (kTextDim);
        g.drawText ("TAKE MANAGEMENT", (int) row.getX() + 12, (int) row.getY() + 4,
                    150, 12, juce::Justification::centredLeft, false);
        if (mode == Mode::recording)
        {
            g.setFont (uiFont (9.0f, false));
            g.setColour (kTextMuted);
            g.drawText ("Available after this take", (int) row.getRight() - 190,
                        (int) row.getY() + 4, 178, 12, juce::Justification::centredRight, false);
        }
    }

    if (mode == Mode::takeManagement)
    {
        const auto summaryBox = juce::Rectangle<float> ((float) x, (float) y + 8.0f, (float) w, 128.0f);
        g.setColour (kInset);
        g.fillRoundedRectangle (summaryBox, 8.0f);
        g.setColour (kInsetBorder);
        g.drawRoundedRectangle (summaryBox.reduced (0.5f), 8.0f, 1.0f);

        const int cellGap = 10;
        const int cellW = (w - 32 - cellGap * 2) / 3;
        const struct TakeItem { const char* title; CalibrationTake id; bool optional; } items[3] = {
            { "ROOM NOISE", CalibrationTake::noise, false },
            { "NORMAL SPEECH", CalibrationTake::speech, false },
            { "LOUD TAKE", CalibrationTake::loud, true }
        };
        for (int i = 0; i < 3; ++i)
        {
            const bool present = proc.hasCalibrationTake (items[i].id);
            const auto cell = juce::Rectangle<float> ((float) (x + 16 + i * (cellW + cellGap)),
                                                      (float) y + 24.0f, (float) cellW, 66.0f);
            g.setColour (present ? juce::Colour (0x1A4E9F72) : kControl);
            g.fillRoundedRectangle (cell, 6.0f);
            g.setColour (present ? kStatusOk.withAlpha (0.5f) : kCardBorder);
            g.drawRoundedRectangle (cell.reduced (0.5f), 6.0f, 1.0f);
            g.setFont (capsFont (8.0f));
            g.setColour (kTextDim);
            g.drawText (items[i].title, cell.toNearestInt().reduced (10, 8).withHeight (12),
                        juce::Justification::centredLeft, false);
            g.setFont (numFont (13.0f, true));
            g.setColour (present ? kStatusOk : kTextSoft);
            const auto dur = present ? juce::String (proc.getCalibrationTakeSeconds (items[i].id), 1) + " s stored"
                                     : (items[i].optional ? "Optional" : "Missing");
            g.drawText (dur, cell.toNearestInt().reduced (10, 26).withHeight (24),
                        juce::Justification::centredLeft, false);
        }
        g.setFont (uiFont (10.0f, false));
        g.setColour (kTextDim);
        g.drawText ("Take audio stays in RAM and is cleared by Reset, state load, or sample-rate change.",
                    x + 16, y + 102, w - 32, 22, juce::Justification::centredLeft, false);
        return;
    }

    // Prompt box (kept visible across prep, countdown, and recording for cohesive layout).
    const int promptH = take == CalibrationTake::speech ? 86 : 66;
    const auto promptBox = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) promptH);
    g.setColour (kInset);
    g.fillRoundedRectangle (promptBox, 8.0f);
    g.setColour (mode == Mode::recording || mode == Mode::countdown ? kAmberBorder : kInsetBorder);
    g.drawRoundedRectangle (promptBox.reduced (0.5f), 8.0f, 1.0f);

    // Inline timer + status badge inside prompt box top-right.
    {
        const float elapsed = mode == Mode::recording ? juce::jlimit (0.0f, 1.0f, progress) * (float) targetSecs : 0.0f;
        const juce::String badgeText = mode == Mode::recording ? "RECORDING"
            : mode == Mode::countdown ? "STARTING IN " + juce::String (std::max (1, countdown))
                                      : "READY";
        const auto badgeCol = mode == Mode::recording ? kAmber : mode == Mode::countdown ? kAccentLight : kTextDim;
        const float bw = textW (capsFont (8.0f), badgeText) + 22.0f;
        const auto pill = juce::Rectangle<float> (promptBox.getRight() - bw - 10.0f, promptBox.getY() + 8.0f, bw, 18.0f);
        g.setColour (mode == Mode::prep ? kControl : kAmberBg);
        g.fillRoundedRectangle (pill, 4.0f);
        g.setColour (mode == Mode::prep ? kCardBorder : kAmberBorder);
        g.drawRoundedRectangle (pill.reduced (0.5f), 4.0f, 1.0f);
        if (mode == Mode::recording)
        {
            g.setColour (kAmber);
            g.fillEllipse (pill.getX() + 6.0f, pill.getCentreY() - 2.5f, 5.0f, 5.0f);
        }
        g.setFont (capsFont (8.0f));
        g.setColour (badgeCol);
        g.drawText (badgeText, pill.toNearestInt().withTrimmedLeft (mode == Mode::recording ? 14 : 4),
                    juce::Justification::centred, false);

        const auto timerTxt = fmtClock (elapsed) + " / " + juce::String (targetSecs) + "s limit";
        g.setFont (numFont (9.0f, false));
        g.setColour (kTextSoft);
        g.drawText (timerTxt, (int) (pill.getX() - 120.0f), (int) pill.getY(), 112, 18,
                    juce::Justification::centredRight, false);
    }

    if (take == CalibrationTake::speech)
    {
        g.setFont (uiFont (13.0f, false));
        g.setColour (kText);
        g.drawFittedText (kSpeechScript, x + 16, y + 28, w - 32, promptH - 36,
                          juce::Justification::topLeft, 4);
    }
    else
    {
        const juce::String msg = take == CalibrationTake::noise
            ? "Clickity-clack your keyboard and mouse" + kDash + "no talking! Records " + juce::String (targetSecs) + " seconds."
            : "Go all out! Shout, cheer, or laugh at the same distance" + kDash + "records " + juce::String (targetSecs) + " seconds.";
        g.setFont (uiFont (12.0f, false));
        g.setColour (kText);
        g.drawFittedText (msg, x + 16, y + 28, w - 32, promptH - 34, juce::Justification::centredLeft, 2);
    }
    y += promptH + 10;

    // Live waveform well with translucent amber envelope fill.
    const int meterAreaH = 44;
    const int preferredWaveH = take == CalibrationTake::speech ? 104 : 120;
    const int waveH = juce::jlimit (88, preferredWaveH,
        bodyBottom - y - meterAreaH - (error.isNotEmpty() ? 32 : 8));
    const auto wf = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) waveH);
    g.setColour (kInset);
    g.fillRoundedRectangle (wf, 8.0f);
    g.setColour (kInsetBorder);
    g.drawRoundedRectangle (wf.reduced (0.5f), 8.0f, 1.0f);

    {
        juce::Graphics::ScopedSaveState clipSave (g);
        juce::Path clip;
        clip.addRoundedRectangle (wf.reduced (1.0f), 8.0f);
        g.reduceClipRegion (clip);

        const float centreY = wf.getCentreY();
        const float ampH = wf.getHeight() * 0.42f;
        g.setColour (kCardBorder.withAlpha (0.45f));
        for (int vi = 1; vi < 8; ++vi)
            g.drawVerticalLine ((int) (wf.getX() + wf.getWidth() * (float) vi / 8.0f), wf.getY(), wf.getBottom());
        g.drawHorizontalLine ((int) (wf.getY() + wf.getHeight() * 0.25f), wf.getX(), wf.getRight());
        g.drawHorizontalLine ((int) (wf.getY() + wf.getHeight() * 0.75f), wf.getX(), wf.getRight());
        g.setColour (kAccent.withAlpha (0.45f));
        g.drawHorizontalLine ((int) centreY, wf.getX(), wf.getRight());

        const int buckets = std::max (60, (int) wf.getWidth() / 3);
        const auto live = proc.getLiveWaveformMinMax (buckets);
        juce::Path envFill;
        bool hasEnv = false;
        for (int b = 0; b < buckets && (size_t) (b * 2 + 1) < live.size(); ++b)
        {
            const float bx = wf.getX() + ((float) b + 0.5f) * wf.getWidth() / (float) buckets;
            const float mx = live[(size_t) (b * 2 + 1)];
            if (mx > 1.0e-4f)
            {
                if (! hasEnv) { envFill.startNewSubPath (bx, centreY); hasEnv = true; }
                envFill.lineTo (bx, centreY - mx * ampH);
            }
        }
        if (hasEnv)
        {
            envFill.lineTo (wf.getRight(), centreY);
            envFill.closeSubPath();
            g.setColour (kAccent.withAlpha (0.14f));
            g.fillPath (envFill);
        }

        g.setColour (mode == Mode::recording ? kAccent : kAccent.withAlpha (0.55f));
        for (int b = 0; b < buckets && (size_t) (b * 2 + 1) < live.size(); ++b)
        {
            const float bx = wf.getX() + ((float) b + 0.5f) * wf.getWidth() / (float) buckets;
            const float mn = live[(size_t) (b * 2)];
            const float mx = live[(size_t) (b * 2 + 1)];
            if (mx > mn + 1.0e-5f)
                g.drawLine (bx, centreY - mx * ampH, bx, centreY - mn * ampH, 2.0f);
        }

        if (mode == Mode::countdown)
        {
            const float r = 34.0f;
            const float cx = wf.getCentreX(), cy = wf.getCentreY();
            g.setColour (kCard.withAlpha (0.90f));
            g.fillEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f);
            g.setColour (kAccent);
            g.drawEllipse (cx - r, cy - r, r * 2.0f, r * 2.0f, 3.0f);
            g.setFont (makeFont ("Segoe UI", 34.0f, true));
            g.setColour (kText);
            g.drawText (juce::String (std::max (1, countdown)),
                        (int) (cx - r), (int) (cy - r), (int) (r * 2.0f), (int) (r * 2.0f),
                        juce::Justification::centred, false);
        }
        g.setFont (uiFont (8.5f, false));
        g.setColour (kTextDim);
        g.drawText ("100 Hz high-pass baseline", (int) wf.getX() + 10, (int) wf.getBottom() - 16, 180, 14,
                    juce::Justification::centredLeft, false);
    }
    y += waveH + 8;

    // Speech / Room level meter bar with optimal green target band.
    {
        const float inputDb = proc.getInputLevelDb();
        const bool silent = proc.isInputSilent();
        const bool isNoise = take == CalibrationTake::noise;
        const bool isClip = inputDb >= -1.0f;
        const bool isOptimal = isNoise ? (inputDb <= -48.0f) : (inputDb >= -26.0f && inputDb <= -10.0f);
        const juce::String lvlLabel = isNoise ? "Room floor: " : "Speech level: ";
        const juce::String lvlState = isClip ? "Clipping!"
            : silent ? (isNoise ? "Clean" : "No signal")
            : isOptimal ? (isNoise ? "Clean" : "Optimal")
            : isNoise ? "Slightly loud"
                      : (inputDb < -26.0f ? "Quiet" : "Loud");
        const auto lvlCol = isClip ? kStatusWarn : (isOptimal || (silent && isNoise)) ? kStatusOk : kAmber;

        g.setFont (uiFont (10.5f, false));
        g.setColour (kTextSoft);
        g.drawText (lvlLabel, x, y, 86, 16, juce::Justification::centredLeft, false);
        g.setFont (uiFont (10.5f, true));
        g.setColour (lvlCol);
        g.drawText (lvlState, x + (isNoise ? 70 : 78), y, 130, 16, juce::Justification::centredLeft, false);

        g.setFont (numFont (10.5f, false));
        g.setColour (isClip ? kStatusWarn : kAmber);
        g.drawText (silent ? "< -90 dBFS" : juce::String (inputDb, 1) + " dBFS",
                    x, y, w, 16, juce::Justification::centredRight, false);

        const auto track = juce::Rectangle<float> ((float) x, (float) (y + 20), (float) w, 8.0f);
        g.setColour (kInset);
        g.fillRoundedRectangle (track, 4.0f);
        g.setColour (kCardBorder);
        g.drawRoundedRectangle (track.reduced (0.5f), 4.0f, 1.0f);

        // Optimal target zone highlight.
        const float zMin = isNoise ? 0.0f : (-26.0f + 60.0f) / 60.0f;
        const float zMax = isNoise ? (-48.0f + 60.0f) / 60.0f : (-10.0f + 60.0f) / 60.0f;
        g.setColour (kStatusOk.withAlpha (0.55f));
        g.fillRoundedRectangle (track.getX() + track.getWidth() * zMin, track.getY() + 1.0f,
                                track.getWidth() * (zMax - zMin), track.getHeight() - 2.0f, 3.0f);

        const float frac = silent ? 0.0f : juce::jlimit (0.0f, 1.0f, (inputDb + 60.0f) / 60.0f);
        if (frac > 0.005f)
        {
            g.setColour (isClip ? kStatusWarn : kAccent);
            g.fillRoundedRectangle (track.getX() + 1.0f, track.getY() + 1.0f,
                                    juce::jmax (4.0f, (track.getWidth() - 2.0f) * frac),
                                    track.getHeight() - 2.0f, 3.0f);
        }
        y += 34;
    }

    if (error.isNotEmpty())
    {
        const auto errBox = juce::Rectangle<float> ((float) x, (float) y, (float) w, 28.0f);
        g.setColour (kAmberBg);
        g.fillRoundedRectangle (errBox, 6.0f);
        g.setColour (kAmberBorder);
        g.drawRoundedRectangle (errBox.reduced (0.5f), 6.0f, 1.0f);
        g.setFont (uiFont (10.0f, true));
        g.setColour (kAmber);
        g.drawFittedText (error, errBox.toNearestInt().reduced (10, 2), juce::Justification::centredLeft, 1);
    }
}

//==============================================================================
TurdPolishAudioProcessorEditor::TurdPolishAudioProcessorEditor (TurdPolishAudioProcessor& p)
    : AudioProcessorEditor (&p),
      processor (p),
      tooltips (this, 450),
      analyzer (p),
      meters (p),
      sessionBar (p),
      chain (p),
      effectsChain (p, true),
      chainOverview (p),
      calModal (p)
{
    updateCheckTarget->editor = this;
    calibrationTakesWerePresent = processor.hasCalibrationTake (CalibrationTake::noise)
        || processor.hasCalibrationTake (CalibrationTake::speech)
        || processor.hasCalibrationTake (CalibrationTake::loud);
    micStatusLabel.setComponentID ("microphone-route-status");
    micStatusLabel.setFont (makeFont ("Segoe UI", 13.0f, false));
    micStatusLabel.setColour (juce::Label::textColourId, kTextSoft);
    micStatusLabel.setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    micStatusLabel.setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    micStatusLabel.setBorderSize (juce::BorderSize<int> (1, 12, 1, 12));
    micStatusLabel.setJustificationType (juce::Justification::centredLeft);
    micStatusLabel.setInterceptsMouseClicks (true, false);
    micStatusLabel.setText (p.wrapperType == juce::AudioProcessor::wrapperType_Standalone
        ? juce::String::fromUTF8 ("Microphone \xE2\x86\x92 CABLE Input")
        : juce::String::fromUTF8 ("Host input \xE2\x86\x92 Plugin output"), juce::dontSendNotification);
    addAndMakeVisible (micStatusLabel);
    if (p.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        muteMicButton.setComponentID ("microphone-live-state");
        muteMicButton.setWantsKeyboardFocus (true);
        muteMicButton.fill = kInset;
        muteMicButton.border = kCardBorder;
        muteMicButton.onFill = kAccent;
        muteMicButton.onTextColour = kDark;
        muteMicButton.fontSize = 9.0f;
        muteMicButton.radius = 14.0f;
        muteMicButton.glyph = ConsoleButton::Glyph::liveMuted;
        muteMicButton.setClickingTogglesState (true);
        auto& param = *p.getAPVTS().getParameter (pid::monitorEnabled);
        muteMicAttachment = std::make_unique<juce::ParameterAttachment> (param, [this] (float)
        {
            updateMicStatus();
        }, nullptr);
        muteMicButton.onClick = [this]
        {
            const auto status = processor.getStandaloneMicStatus();
            const bool wantsMuted = muteMicButton.getToggleState();
            if (! wantsMuted && (status.action.isNotEmpty() || status.inputMuted))
                processor.recoverStandaloneMic (muteMicButton);
            else if (! status.action.isNotEmpty() && ! status.inputMuted && muteMicAttachment != nullptr)
                muteMicAttachment->setValueAsCompleteGesture (wantsMuted ? 0.0f : 1.0f);
            updateMicStatus();
        };
        addAndMakeVisible (muteMicButton);
        micCheckButton.setComponentID ("microphone-connection-check");
        micCheckButton.setButtonText ("Signal Check");
        micCheckButton.glyph = ConsoleButton::Glyph::signal;
        micCheckButton.fill = juce::Colours::transparentBlack;
        micCheckButton.border = juce::Colours::transparentBlack;
        micCheckButton.textColour = kTextSoft;
        micCheckButton.radius = 4.0f;
        micCheckButton.fontSize = 9.0f;
        micCheckButton.setWantsKeyboardFocus (true);
        micCheckButton.setTooltip ("Check that TurdPolish receives your microphone and that other apps can use its virtual microphone.");
        micCheckButton.onClick = [this] { processor.showSignalCheck (micCheckButton); };
        addChildComponent (micCheckButton);
        muteMicAttachment->sendInitialUpdate();
    }

    helpButton.setButtonText ("Help");
    helpButton.setComponentID ("help");
    helpButton.fill = kCard;
    helpButton.fill = juce::Colours::transparentBlack;
    helpButton.border = juce::Colours::transparentBlack;
    helpButton.textColour = kTextSoft;
    helpButton.radius = 4.0f;
    helpButton.fontSize = 9.0f;
    helpButton.glyph = ConsoleButton::Glyph::info;
    helpButton.setTooltip ("Open the user guide on GitHub");
    const auto openGuide = []
    {
        const juce::URL guide ("https://github.com/alexander-shch/TurdPolish/blob/main/docs/USER_GUIDE.md");
        if (! guide.launchInDefaultBrowser())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                "TurdPolish Help", "Could not open the browser. Visit " + guide.toString (false));
    };
    helpButton.onClick = [this, openGuide]
    {
        if (processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone)
        {
            openGuide();
            return;
        }

        juce::PopupMenu menu;
        menu.setLookAndFeel (&getLookAndFeel());
        menu.addItem (1, "User guide");
        if (processor.supportsStandalone()) menu.addItem (2, "Signal Check");
        menu.addItem (3, "Check for updates", ! updateCheckRunning);
        juce::Component::SafePointer<TurdPolishAudioProcessorEditor> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&helpButton),
            [safe, openGuide] (int choice)
            {
                if (safe == nullptr) return;
                if (choice == 1) openGuide();
                if (choice == 2) safe->processor.showSignalCheck (safe->helpButton);
                if (choice == 3) safe->checkForUpdates();
            });
    };
    if (p.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
        helpButton.setTooltip ("Open the user guide or check for updates.");
    addChildComponent (helpButton);

    presetButton.setButtonText ("Presets");
    presetButton.setComponentID ("active-preset-status");
    presetButton.border = kCardBorder;
    presetButton.fontSize = 13.0f;
    presetButton.setTooltip ("Choose, save, import, or export presets");
    presetButton.onClick = [this] { showPresetMenu(); };
    addAndMakeVisible (presetButton);
    presetModifiedBadge.setText ("Modified", juce::dontSendNotification);
    presetModifiedBadge.setComponentID ("preset-modified-badge");
    presetModifiedBadge.setFont (capsFont (8.5f));
    presetModifiedBadge.setColour (juce::Label::textColourId, kAmber);
    presetModifiedBadge.setColour (juce::Label::backgroundColourId, kAmberBg);
    presetModifiedBadge.setColour (juce::Label::outlineColourId, kAmberBorder);
    presetModifiedBadge.setBorderSize (juce::BorderSize<int> (1));
    presetModifiedBadge.setJustificationType (juce::Justification::centred);
    presetModifiedBadge.setInterceptsMouseClicks (false, false);
    addChildComponent (presetModifiedBadge);
    for (int slot = 0; slot < (int) pinnedPresetButtons.size(); ++slot)
    {
        auto& button = pinnedPresetButtons[(size_t) slot];
        button.setComponentID ("preset-quick-slot-" + juce::String (slot + 1));
        button.fill = kControl;
        button.border = kCardBorder;
        button.textColour = kTextSoft;
        button.fontSize = 9.0f;
        button.radius = 5.0f;
        button.glyph = slot == 0 ? ConsoleButton::Glyph::slotOne : ConsoleButton::Glyph::slotTwo;
        button.onClick = [this, slot] { applyPinnedPresetSlot (slot); };
        addChildComponent (button);

        auto& saveButton = pinnedPresetSaveButtons[(size_t) slot];
        saveButton.setComponentID ("preset-quick-slot-save-" + juce::String (slot + 1));
        saveButton.setTitle ("Save current settings to quick switch slot " + juce::String (slot + 1));
        saveButton.setTooltip ("Save the current settings as a user preset and assign it to quick switch slot "
                               + juce::String (slot + 1) + ".");
        saveButton.setWantsKeyboardFocus (true);
        saveButton.fill = juce::Colours::transparentBlack;
        saveButton.border = juce::Colours::transparentBlack;
        saveButton.textColour = kTextSoft;
        saveButton.radius = 4.0f;
        saveButton.fontSize = 9.0f;
        saveButton.glyph = ConsoleButton::Glyph::save;
        saveButton.onClick = [this, slot] { savePresetToLibrary (slot); };
        addChildComponent (saveButton);
    }

    resetButton.setButtonText ("Reset...");
    resetButton.setComponentID ("reset-sound-settings");
    resetButton.fill = kControl;
    resetButton.fill = juce::Colours::transparentBlack;
    resetButton.border = juce::Colours::transparentBlack;
    resetButton.textColour = kTextSoft;
    resetButton.radius = 4.0f;
    resetButton.fontSize = 9.0f;
    resetButton.glyph = ConsoleButton::Glyph::reset;
    resetButton.setTooltip ("Reset sound settings. Clears Reference Match and recorded calibration takes. Keeps the learned noise profile and mic mute. This also clears Undo history.");
    resetButton.onClick = [this] { confirmReset(); };
    addChildComponent (resetButton);

    calibrateButton.radius = 6.0f;
    calibrateButton.fontSize = 13.5f;
    calibrateButton.glyph = ConsoleButton::Glyph::calibrate;
    calibrateButton.bold = true;
    calibrateButton.setComponentID ("primary-mic-setup");
    calibrateButton.setTooltip ("Follow a guided mic setup with room noise and normal speech. The louder sample is optional.");
    setCalibrateIdle();
    calibrateButton.onClick = [this] { startStopCalibration(); };
    addAndMakeVisible (calibrateButton);

    recalibrateButton.setButtonText ("Recalibrate");
    recalibrateButton.fill = kControl;
    recalibrateButton.onFill = kControl;
    recalibrateButton.border = kCardBorder;
    recalibrateButton.textColour = kText;
    recalibrateButton.onTextColour = kText;
    recalibrateButton.radius = 6.0f;
    recalibrateButton.fontSize = 12.0f;
    recalibrateButton.glyph = ConsoleButton::Glyph::reset;
    recalibrateButton.setTooltip ("Re-run calibration from the takes you already captured, without recording again. "
                                  "Re-applies Reference Match when a reference sample is loaded.");
    recalibrateButton.onClick = [this] { beginGuidedAnalysis (true); };
    recalibrateButton.setEnabled (false);
    addAndMakeVisible (recalibrateButton);
    recalibrateButton.setVisible (true);

    analyzer.onGuidedAction = [this] (int action) { handleGuidedAction (action); };
    analyzer.onClearReferenceMatch = [this]
    {
        referenceStatus = "Reference Match cleared" + kDot + "Calibrated chain restored";
        referenceStatusUntil = juce::Time::getMillisecondCounterHiRes() + 6000.0;
    };

    referenceButton.setButtonText ("Reference Match");
    referenceButton.border = kCardBorder;
    referenceButton.fontSize = 12.0f;
    referenceButton.onClick = [this]
    {
        if (processor.hasReferenceSource())
        {
            chooseReference();
            return;
        }
        juce::PopupMenu menu;
        menu.setLookAndFeel (&getLookAndFeel());
        menu.addItem (1, "Record 8 seconds of my voice");
        menu.addItem (2, "Load my saved raw WAV...");
        auto safe = juce::Component::SafePointer<TurdPolishAudioProcessorEditor> (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&referenceButton),
            [safe] (int choice)
            {
                if (safe == nullptr) return;
                if (choice == 1) safe->captureReferenceSource();
                if (choice == 2) safe->chooseSessionWav (true);
            });
    };
    consolePage.addAndMakeVisible (referenceButton);
    // Keep an enabled tooltip target over the disabled button.
    referenceUnavailable.setInterceptsMouseClicks (true, false);
    referenceUnavailable.setAccessible (false);
    consolePage.addChildComponent (referenceUnavailable);

    consolePage.addAndMakeVisible (analyzer);
    meters.setComponentID ("meter-card");
    consolePage.addAndMakeVisible (meters);
    sessionBar.setComponentID ("session-bar");
    consolePage.addAndMakeVisible (sessionBar);
    sessionBar.attachHeaderControls (*this);
    sessionBar.onReferenceSummaryClick = [this]
    {
        const bool open = ! analysisHeader.getToggleState();
        setAnalysisExpanded (open);
        if (open) revealPanel (analysisHeader, analyzer.getHeight() + 40);
    };
    consolePage.addAndMakeVisible (analysisHeader);
    analysisHeader.setComponentID ("reference-analysis-disclosure");
    analysisHeader.setButtonText ("Live scope & calibration");
    analysisHeader.setToggleState (false, juce::dontSendNotification);
    processingHeader.setComponentID ("sound-controls-disclosure");
    consolePage.addAndMakeVisible (processingHeader);
    processingHeader.setToggleState (true, juce::dontSendNotification);
    chainRailFrame.setComponentID ("signal-chain-frame");
    consolePage.addAndMakeVisible (chainRailFrame);
    chainRailTitle.setComponentID ("signal-chain-title");
    chainRailTitle.setText ("PROCESSING CHAIN", juce::dontSendNotification);
    chainRailTitle.setFont (sectionFont());
    chainRailTitle.setColour (juce::Label::textColourId, kTextDim);
    chainRailTitle.setInterceptsMouseClicks (false, false);
    consolePage.addAndMakeVisible (chainRailTitle);
    chainOrderButton.setComponentID ("signal-chain-order");
    chainOrderButton.setButtonText ("ORDER");
    chainOrderButton.setTooltip ("Review the signal order and reset a custom order.");
    chainOrderButton.setWantsKeyboardFocus (true);
    chainOrderButton.fill = kInset;
    chainOrderButton.border = kCardBorder;
    chainOrderButton.textColour = kTextSoft;
    chainOrderButton.radius = 6.0f;
    chainOrderButton.fontSize = 9.5f;
    chainOrderButton.onClick = [this] { chain.openOrderMenu (&chainOrderButton); };
    consolePage.addAndMakeVisible (chainOrderButton);
    chainAddButton.setComponentID ("signal-chain-add");
    chainAddButton.setButtonText ({});
    chainAddButton.setTitle ("Add processor");
    chainAddButton.setTooltip ("Add a processor to the signal chain (A). Hover an arrow between processors to insert at a specific slot.");
    chainAddButton.glyph = ConsoleButton::Glyph::plus;
    chainAddButton.fill = kAmberBg;
    chainAddButton.border = kAccent;
    chainAddButton.textColour = kAccent;
    chainAddButton.radius = 14.0f;
    chainAddButton.onClick = [this] { chain.openAddMenu (&chainAddButton); };
    consolePage.addAndMakeVisible (chainAddButton);
    chainGlobalButton.setComponentID ("signal-chain-global");
    chainGlobalButton.setButtonText ("Global");
    chainGlobalButton.setTooltip ("Open global input, output, and monitoring controls.");
    chainGlobalButton.fill = kInset;
    chainGlobalButton.border = kCardBorder;
    chainGlobalButton.radius = 6.0f;
    chainGlobalButton.fontSize = 11.0f;
    chainGlobalButton.onClick = [this] { selectModule (moduleCount); };
    consolePage.addAndMakeVisible (chainGlobalButton);
    chainResetButton.setComponentID ("signal-chain-reset-order");
    chainResetButton.setButtonText ("Reset");
    chainResetButton.setTooltip ("Reset the signal chain to its recommended order.");
    chainResetButton.setTooltip ("Restore the default processor order.");
    chainResetButton.fill = kInset;
    chainResetButton.border = kCardBorder;
    chainResetButton.radius = 6.0f;
    chainResetButton.fontSize = 10.5f;
    chainResetButton.onClick = [this] { chain.resetOrder(); };
    consolePage.addAndMakeVisible (chainResetButton);
    chain.setComponentID ("signal-chain-rail");
    chainOverview.setComponentID ("chain-overview");
    consolePage.addAndMakeVisible (chainOverview);
    chainOverview.onSelect = [this] (int index)
    {
        selectModule (index);
        revealPanel (processingHeader, 170);
    };
    analysisHeader.onClick = [this]
    {
        setAnalysisExpanded (analysisHeader.getToggleState());
        if (analysisHeader.getToggleState()) revealPanel (analysisHeader, 160);
    };
    processingHeader.onClick = [this]
    {
        updatePanelVisibility();
        resized();
        if (processingHeader.getToggleState()) revealPanel (processingHeader, 170);
    };
    sessionBar.onLoadWav = [this] { chooseSessionWav (false); };
    sessionBar.onQuickTest = [this] { startQuickVoiceTest(); };
    consoleViewport.setScrollBarsShown (true, false);
    consoleViewport.setScrollBarThickness (12);
    consoleViewport.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, kTextMuted.withAlpha (0.62f));
    consoleViewport.getVerticalScrollBar().setColour (juce::ScrollBar::trackColourId, kBg);
    consoleViewport.getVerticalScrollBar().setColour (juce::ScrollBar::backgroundColourId, kBg);
    consoleViewport.setComponentID ("console-viewport");
    consoleViewport.setSingleStepSizes (0, 36);
    consoleViewport.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::never);
    consoleViewport.setViewedComponent (&consolePage, false);
    addAndMakeVisible (consoleViewport);
    chainViewport.setComponentID ("signal-chain-viewport");
    chainViewport.setScrollBarsShown (false, true);
    chainViewport.setScrollBarThickness (5);
    chainViewport.setSingleStepSizes (32, 0);
    chainViewport.getHorizontalScrollBar().setColour (juce::ScrollBar::thumbColourId, kCardBorder.brighter (0.2f));
    chainViewport.getHorizontalScrollBar().setColour (juce::ScrollBar::trackColourId, kInset);
    chainViewport.getHorizontalScrollBar().setColour (juce::ScrollBar::backgroundColourId, kInset);
    chainViewport.setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::never);
    chainViewport.setViewedComponent (&chain, false);
    meters.onReset = [this] { processor.resetLoudness(); };
    consolePage.addAndMakeVisible (chainViewport);
    chainRailTitle.toFront (false);
    chainOrderButton.toFront (false);
    chainAddButton.toFront (false);
    chainGlobalButton.toFront (false);
    chainResetButton.toFront (false);
    chain.onSelect = [this] (int index) { selectModule (index); };
    consolePage.addChildComponent (effectsChain);
    effectsChain.onSelect = [this] (int index) { selectModule (index); };
    addAndMakeVisible (footer);

    for (auto* g : chainGroups)
    {
        auto panel = std::make_unique<ModulePanel> (processor, g, descriptionForGroup (g));
        consolePage.addChildComponent (*panel);
        modules.push_back (std::move (panel));
    }
    chain.setSelected (selectedModule);
    effectsChain.setSelected (selectedModule);
    updatePanelVisibility();

    presetStatus.setComponentID ("active-preset-status");
    // The active preset and its Modified state live in the header pill.

    if (p.supportsStandalone())
    {
        shortcutsButton.setComponentID ("keyboard-shortcuts");
        shortcutsButton.setButtonText ("Shortcuts");
        shortcutsButton.setTooltip ("View or change the Windows shortcuts for mute, showing TurdPolish, and switching presets.");
        shortcutsButton.setWantsKeyboardFocus (true);
        shortcutsButton.fill = juce::Colours::transparentBlack;
        shortcutsButton.border = juce::Colours::transparentBlack;
        shortcutsButton.textColour = kTextSoft;
        shortcutsButton.radius = 4.0f;
        shortcutsButton.fontSize = 9.0f;
        shortcutsButton.glyph = ConsoleButton::Glyph::keyboard;
        shortcutsButton.onClick = [this] { processor.showShortcutMenu (shortcutsButton); };
        addChildComponent (shortcutsButton);
    }

    utilityButton.setButtonText ("Options");
    utilityButton.setComponentID ("console-utilities");
    utilityButton.fill = kControl;
    utilityButton.border = kCardBorder;
    utilityButton.fontSize = 10.5f;
    utilityButton.radius = 6.0f;
    utilityButton.setTooltip ("More options, help, reset, and keyboard shortcuts");
    utilityButton.onClick = [this]
    {
        juce::PopupMenu menu;
        menu.setLookAndFeel (&getLookAndFeel());
        menu.addItem (1, "Help and updates");
        menu.addItem (2, "Reset sound controls");
        if (processor.supportsStandalone()) menu.addItem (3, "Keyboard shortcuts");
        juce::Component::SafePointer<TurdPolishAudioProcessorEditor> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&utilityButton),
            [safe] (int choice)
            {
                if (safe == nullptr) return;
                if (choice == 1) safe->helpButton.triggerClick();
                else if (choice == 2) safe->confirmReset();
                else if (choice == 3) safe->processor.showShortcutMenu (safe->utilityButton);
            });
    };
    addChildComponent (utilityButton);
    updatePresetView();

    calModal.onReady  = [this] { startStepCountdown(); };
    calModal.onSkip   = [this] { skipCurrentStep(); };
    calModal.onStop   = [this] { startStopCalibration(); };
    calModal.onCancel = [this] { cancelGuidedCalibration(); };
    calModal.onTakeAction = [this] (int action) { handleGuidedAction (action); };
    calModal.onChangeMic = [this] (juce::Component& anchor)
    {
        processor.chooseStandaloneMic (anchor);
        updateMicStatus();
        updateCalibrationModal();
    };
    calModal.onDone = [this] { dismissCalibrationComplete(); };
    addChildComponent (calModal);
    calModal.setAlwaysOnTop (true);

    if (auto r = processor.getLatestResult())
        if (r->valid)
            analyzer.setResult (r);

    // Reopening the editor in the middle of a take / analysis (or after an uncollected
    // take): pick the state back up so the timer finishes the flow.
    if (processor.isCalRecording() || processor.isCalibrationStartPending() || processor.isAnalysisReady())
    {
        setCalibrationPhase (CalPhase::recording);
        calTake = processor.getActiveCalibrationTake();
        calWaitTicks = 0;
        showGuidedRecording();
        setCalibrateRecording();
        updateCalibrationModal();
    }
    else if (processor.isCalibrationAnalysisRunning() || processor.hasPendingCalibrationResult())
    {
        setCalibrationPhase (CalPhase::analyzing);
        GuidedPrompt gp;
        gp.stage = GuidedPrompt::analyzing;
        gp.step = "ANALYZING TAKES";
        gp.message = "Making your microphone sound dreamy...";
        analyzer.setGuided (gp);
        setCalibrateAnalyzing();
        updateCalibrationModal();
    }

    beforeState = processor.getAPVTS().getRawParameterValue (pid::compareDry)->load() > 0.5f;
    analyzer.setCompareBefore (beforeState);
    if (beforeState) setAnalysisExpanded (true);
    paramSignature = computeParameterSignature (processor);

    setLookAndFeel (&lnf);
    setResizable (true, true);
    setResizeLimits (800, 640, 1400, 1300);
    setSize (880, 720);
    timerCallback();
    historyStates.push_back (captureHistory());
    pendingHistory = historyStates.front();
    startTimerHz (30);
}

TurdPolishAudioProcessorEditor::~TurdPolishAudioProcessorEditor()
{
    // Recording and analysis have processor-owned guards. Clear the editor-only
    // prep/countdown/loud-choice lock when this view is closed.
    processor.setGuidedCalibrationUiBusy (false);
    if (quickTestCaptureActive)
        processor.requestSessionStop();
    updateCheckTarget->editor = nullptr;
    stopTimer();
    setLookAndFeel (nullptr);
}

void TurdPolishAudioProcessorEditor::showReferenceStatus (juce::String text, double durationMs)
{
    referenceStatus = std::move (text);
    referenceStatusUntil = juce::Time::getMillisecondCounterHiRes() + durationMs;
}

void TurdPolishAudioProcessorEditor::chooseReference()
{
    referenceChooser = std::make_unique<juce::FileChooser> (
        "Choose a clean reference voice recording", juce::File(), "*.wav;*.flac;*.aif;*.aiff");
    auto safe = juce::Component::SafePointer<TurdPolishAudioProcessorEditor> (this);
    referenceChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe] (const juce::FileChooser& chooser)
        {
            if (safe == nullptr || chooser.getResult() == juce::File()) return;
            if (! safe->processor.startReferenceMatch (chooser.getResult()))
                safe->showReferenceStatus ("Could not start Reference Match. Check the source and reference files.");
        });
}

void TurdPolishAudioProcessorEditor::chooseSessionWav (bool continueToReference)
{
    if (referenceCaptureDeadline > 0.0 || processor.isSessionImportBusy() || processor.isReferenceMatchRunning())
        return;
    auto directory = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                         .getChildFile ("TurdPolish").getChildFile ("Sessions");
    if (! directory.isDirectory())
        directory = directory.getParentDirectory().getParentDirectory();
    sessionChooser = std::make_unique<juce::FileChooser> ("Load your raw mic WAV", directory, "*.wav");
    auto safe = juce::Component::SafePointer<TurdPolishAudioProcessorEditor> (this);
    sessionChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [safe, continueToReference] (const juce::FileChooser& chooser)
        {
            if (safe == nullptr || chooser.getResult() == juce::File()) return;
            if (safe->processor.startSessionImport (chooser.getResult()))
                safe->referenceAfterImport = continueToReference;
            else
                safe->showReferenceStatus ("Could not start loading the raw WAV.");
        });
}

void TurdPolishAudioProcessorEditor::captureReferenceSource()
{
    if (! processor.hasSavedCalibration() || processor.isSessionImportBusy() || processor.isSessionRecording()
        || processor.isSessionStartPending() || processor.isCalRecording() || processor.isReferenceMatchRunning())
        return;
    processor.requestSessionStart (8.0);
    referenceCaptureDeadline = juce::Time::getMillisecondCounterHiRes() + 12000.0;
}

void TurdPolishAudioProcessorEditor::startQuickVoiceTest()
{
    if (quickTestCaptureActive)
    {
        if (processor.isSessionRecording())
        {
            processor.requestSessionStop();
            sessionBar.setStatus ("Finishing the voice test...", false, 5000.0);
        }
        return;
    }

    if (processor.isSessionImportBusy() || processor.isSessionRecording() || processor.isSessionStartPending()
        || processor.isCalRecording() || processor.isCalibrationStartPending()
        || processor.isCalibrationAnalysisRunning() || processor.hasPendingCalibrationResult()
        || processor.isReferenceMatchRunning()
        || referenceCaptureDeadline > 0.0)
    {
        sessionBar.setStatus ("Finish the current audio task before starting a mic test.", true);
        return;
    }

    auto safe = juce::Component::SafePointer<TurdPolishAudioProcessorEditor> (this);
    auto begin = [safe]
    {
        if (safe == nullptr) return;
        safe->processor.requestSessionStart (5.0);
        safe->quickTestCaptureActive = true;
        safe->quickTestCaptureDeadline = juce::Time::getMillisecondCounterHiRes() + 12000.0;
        safe->sessionBar.setQuickTestState (SessionBar::QuickTestState::starting);
        safe->sessionBar.setStatus ("Speak naturally for up to five seconds. You can stop early.", false, 12000.0);
    };

    if (processor.hasSession())
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon,
            "Replace the current session?",
            "The new mic test will replace the current in-memory listening session. Any WAV files already saved will stay untouched.",
            "Replace", "Cancel", this,
            juce::ModalCallbackFunction::create ([begin] (int choice)
            {
                if (choice == 1) begin();
            }));
        return;
    }

    begin();
}

void TurdPolishAudioProcessorEditor::checkForUpdates()
{
    if (updateCheckRunning) return;
    updateCheckRunning = true;
    const auto target = updateCheckTarget;
    const bool started = juce::Thread::launch ([target]
    {
        const auto result = turdpolish::updates::fetchLatestRelease();
        juce::MessageManager::callAsync ([target, result]
        {
            auto* editor = target->editor;
            if (editor == nullptr) return;
            editor->updateCheckRunning = false;
            const auto& latestTag = result.tag;
            const auto latest = turdpolish::updates::parseReleaseVersion (latestTag.toStdString());
            const auto installed = turdpolish::updates::parseReleaseVersion (TURDPOLISH_BUILD_VERSION);
            const juce::String title ("TurdPolish Updates");
            if (! latest || ! installed)
            {
                const auto message = result.status == 403 || result.status == 429
                    ? "GitHub is limiting update checks. Please try again later."
                    : "Could not check for updates. Check your internet connection and try again.";
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, title, message);
                return;
            }
            if (*latest <= *installed)
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, title,
                    "No newer release found. Installed version: " + juce::String (TURDPOLISH_BUILD_VERSION) + ".");
                return;
            }
            const auto releaseUrl = juce::URL ("https://github.com/alexander-shch/TurdPolish/releases/tag/" + latestTag);
            juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::InfoIcon, title,
                "Version " + latestTag + " is available. You have " + juce::String (TURDPOLISH_BUILD_VERSION) + ".",
                "Open release", "Later", editor,
                juce::ModalCallbackFunction::create ([releaseUrl] (int choice)
                {
                    if (choice == 1) releaseUrl.launchInDefaultBrowser();
                }));
        });
    });
    if (! started)
    {
        updateCheckRunning = false;
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
            "TurdPolish Updates", "Could not start the update check. Please try again.");
    }
}

std::vector<float> TurdPolishAudioProcessorEditor::captureHistory() const
{
    std::vector<float> values;
    for (auto* p : processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p);
        const auto id = ranged != nullptr ? ranged->getParameterID() : juce::String();
        const bool transport = id == pid::monitorEnabled || id == pid::compareDry
                            || id == pid::compareMatch || id == pid::liveBypass;
        values.push_back (transport ? 0.0f : p->getValue());
    }
    return values;
}

void TurdPolishAudioProcessorEditor::commitHistory()
{
    auto values = captureHistory();
    pendingHistory = values;
    if (historyStates.empty()) { historyStates.push_back (values); historyIndex = 0; return; }
    if (values == historyStates[historyIndex]) return;
    historyStates.resize (historyIndex + 1);
    historyStates.push_back (std::move (values));
    if (historyStates.size() > 40) historyStates.erase (historyStates.begin());
    historyIndex = historyStates.size() - 1;
}

void TurdPolishAudioProcessorEditor::pollHistory (double now)
{
    if (now < nextHistoryPoll) return;
    nextHistoryPoll = now + 150;
    auto values = captureHistory();
    if (values != pendingHistory)
    {
        pendingHistory = std::move (values);
        historyChangedAt = now;
    }
    else if (now - historyChangedAt > 500) commitHistory();
}

void TurdPolishAudioProcessorEditor::moveHistory (int direction)
{
    commitHistory();
    if (historyStates.empty()) return;
    const int next = (int) historyIndex + direction;
    if (next < 0 || next >= (int) historyStates.size()) return;
    historyIndex = (size_t) next;
    const auto& values = historyStates[historyIndex];
    int i = 0;
    for (auto* p : processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p);
        const auto id = ranged != nullptr ? ranged->getParameterID() : juce::String();
        const bool transport = id == pid::monitorEnabled || id == pid::compareDry
                            || id == pid::compareMatch || id == pid::liveBypass;
        if (! transport && (size_t) i < values.size() && p->getValue() != values[(size_t) i])
        {
            p->beginChangeGesture(); p->setValueNotifyingHost (values[(size_t) i]); p->endChangeGesture();
        }
        ++i;
    }
    pendingHistory = captureHistory();
}

void TurdPolishAudioProcessorEditor::choosePreset (bool save)
{
    auto directory = turdpolish::userPresetDirectory();
    if (save) directory.createDirectory();
    if (! directory.isDirectory()) directory = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);
    const auto safeStem = juce::File::createLegalFileName (processor.getActivePresetName());
    auto initial = save ? directory.getChildFile (safeStem + ".turdpolish") : directory;
    presetChooser = std::make_unique<juce::FileChooser> (
        save ? "Export preset for sharing" : "Import shared preset", initial, "*.turdpolish");
    auto safe = juce::Component::SafePointer<TurdPolishAudioProcessorEditor> (this);
    const int chooserFlags = save ? (juce::FileBrowserComponent::saveMode
                               | juce::FileBrowserComponent::warnAboutOverwriting)
                           : (juce::FileBrowserComponent::openMode
                               | juce::FileBrowserComponent::canSelectFiles);
    presetChooser->launchAsync (chooserFlags, [safe, save] (const juce::FileChooser& chooser)
    {
        if (safe == nullptr) return;
        auto file = chooser.getResult();
        if (file == juce::File()) return;
        juce::String error;
        if (save)
        {
            if (! file.hasFileExtension ("turdpolish")) file = file.withFileExtension ("turdpolish");
            auto xml = safe->processor.createPresetXml (safe->processor.getActivePresetName(), false);
            if (xml == nullptr || ! xml->writeTo (file))
                error = "Could not export the preset.";
        }
        else
        {
            auto xml = file.getSize() <= 1024 * 1024 ? juce::parseXML (file) : nullptr;
            if (xml == nullptr || ! xml->hasTagName ("TurdPolishPreset"))
                error = "The preset could not be read.";
            else
            {
                auto destination = file;
                const auto folder = turdpolish::userPresetDirectory();
                if (! file.isAChildOf (folder))
                {
                    folder.createDirectory();
                    auto stem = juce::File::createLegalFileName (file.getFileNameWithoutExtension());
                    destination = folder.getChildFile (stem + ".turdpolish");
                    int suffix = 2;
                    while (destination.existsAsFile())
                        destination = folder.getChildFile (stem + " (" + juce::String (suffix++) + ").turdpolish");
                    if (! file.copyFileTo (destination))
                        error = "Could not add the preset to your preset pool.";
                }
                if (error.isEmpty() && ! safe->processor.applyUserPresetFile (destination, error))
                {
                    if (destination != file) destination.deleteFile();
                    if (error.isEmpty()) error = "Could not load the preset.";
                }
                if (error.isEmpty())
                {
                    safe->commitHistory();
                    safe->analyzer.setResult (safe->processor.getLatestResult());
                    safe->analyzer.refreshReference();
                    safe->chainOverview.refresh();
                    safe->updatePresetView();
                }
            }
        }
        if (error.isNotEmpty())
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                "TurdPolish Presets", error);
        else
        {
            safe->presetButton.setButtonText (save ? "Exported" : "Imported");
            safe->presetFlashUntil = juce::Time::getMillisecondCounterHiRes() + 2200;
        }
    });
}

void TurdPolishAudioProcessorEditor::savePresetToLibrary (int pinSlot)
{
    const auto defaultName = processor.getActivePresetName() == "Custom"
        ? juce::String ("My preset") : processor.getActivePresetName() + " Copy";
    auto* dialog = new juce::AlertWindow ("Save user preset", "Save the current settings as a new user preset.",
                                          juce::MessageBoxIconType::NoIcon);
    dialog->addTextEditor ("presetName", defaultName, "Preset name");
    dialog->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    dialog->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    auto safe = juce::Component::SafePointer<TurdPolishAudioProcessorEditor> (this);
    juce::Component::SafePointer<juce::AlertWindow> safeDialog (dialog);
    dialog->enterModalState (true, juce::ModalCallbackFunction::create ([safe, safeDialog, pinSlot] (int result)
    {
        if (safe == nullptr || safeDialog == nullptr || result != 1) return;
        auto name = safeDialog->getTextEditorContents ("presetName").trim();
        if (name.isEmpty()) return;
        auto folder = turdpolish::userPresetDirectory();
        if (! folder.createDirectory() && ! folder.isDirectory())
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                "Save user preset", "Could not create the user preset folder.");
            return;
        }
        const auto stem = juce::File::createLegalFileName (name);
        auto file = folder.getChildFile (stem + ".turdpolish");
        int suffix = 2;
        while (file.existsAsFile())
            file = folder.getChildFile (stem + " (" + juce::String (suffix++) + ").turdpolish");
        auto xml = safe->processor.createPresetXml (name, true);
        if (xml == nullptr || ! xml->writeTo (file))
        {
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                "Save user preset", "Could not save the user preset.");
            return;
        }
        const auto id = turdpolish::userPresetId (file);
        safe->processor.setActivePresetName (name, false, id);
        if (juce::isPositiveAndBelow (pinSlot, 2))
            safe->processor.setPinnedPresetSlot (pinSlot, id);
        safe->commitHistory();
        safe->updatePresetView();
        safe->presetButton.setButtonText ("Saved");
        safe->presetFlashUntil = juce::Time::getMillisecondCounterHiRes() + 2200.0;
    }), true);
}

void TurdPolishAudioProcessorEditor::deleteUserPreset (const juce::File& file)
{
    auto safe = juce::Component::SafePointer<TurdPolishAudioProcessorEditor> (this);
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon,
        "Delete user preset", "Delete “" + file.getFileNameWithoutExtension() + "”? Factory presets cannot be deleted.",
        "Delete", "Cancel", this, juce::ModalCallbackFunction::create ([safe, file] (int result)
        {
            if (safe == nullptr || result != 1) return;
            if (! file.deleteFile())
            {
                juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                    "Delete user preset", "Could not delete the user preset file.");
                return;
            }
            if (safe->processor.getActivePresetId() == turdpolish::userPresetId (file))
                safe->processor.setActivePresetName ("Custom", false, "custom");
            safe->updatePresetView();
        }));
}

void TurdPolishAudioProcessorEditor::showPresetMenu()
{
    constexpr int applyFactoryBase = 100;
    constexpr int applyUserBase = 200;
    constexpr int deleteUserBase = 300;
    constexpr int saveCurrent = 1, importPreset = 2, exportPreset = 3, undo = 4, redo = 5;
    juce::PopupMenu menu, available, remove, pinFirst, pinSecond;
    menu.setLookAndFeel (&getLookAndFeel());
    available.setLookAndFeel (&getLookAndFeel());
    remove.setLookAndFeel (&getLookAndFeel());
    pinFirst.setLookAndFeel (&getLookAndFeel());
    pinSecond.setLookAndFeel (&getLookAndFeel());
    struct PinChoice { int menuId, slot; juce::String id; };
    std::vector<PinChoice> pinChoices;
    int nextPinChoice = 400;
    const auto pinnedSlots = processor.getPinnedPresetSlots();
    auto addPinChoice = [&] (juce::PopupMenu& target, int slot, const juce::String& label, const juce::String& id)
    {
        const int menuId = nextPinChoice++;
        target.addItem (menuId, label, true, pinnedSlots[(size_t) slot] == id);
        pinChoices.push_back ({ menuId, slot, id });
    };
    const auto currentId = processor.getActivePresetId();
    const auto& factories = factoryPresets();
    for (int i = 0; i < (int) factories.size(); ++i)
    {
        const auto id = turdpolish::factoryPresetId (i);
        available.addItem (applyFactoryBase + i, factories[(size_t) i].name, true,
                           currentId == id);
        addPinChoice (pinFirst, 0, factories[(size_t) i].name, id);
        addPinChoice (pinSecond, 1, factories[(size_t) i].name, id);
    }
    const auto userFiles = turdpolish::listUserPresetFiles();
    if (! userFiles.empty()) available.addSeparator();
    for (int i = 0; i < (int) userFiles.size(); ++i)
    {
        const auto label = userFiles[(size_t) i].getFileNameWithoutExtension();
        const auto id = turdpolish::userPresetId (userFiles[(size_t) i]);
        available.addItem (applyUserBase + i, label, true,
                           currentId == id);
        remove.addItem (deleteUserBase + i, label);
        addPinChoice (pinFirst, 0, label, id);
        addPinChoice (pinSecond, 1, label, id);
    }
    menu.addSubMenu ("Available presets", available);
    menu.addSubMenu ("Set quick switch slot 1", pinFirst);
    menu.addSubMenu ("Set quick switch slot 2", pinSecond);
    menu.addItem (saveCurrent, "Save current as a new user preset...");
    menu.addItem (importPreset, "Import shared preset...");
    menu.addItem (exportPreset, "Export current preset for sharing...");
    if (! userFiles.empty()) menu.addSubMenu ("Delete user preset", remove);
    menu.addSeparator();
    menu.addItem (undo, "Undo parameter changes", historyIndex > 0);
    menu.addItem (redo, "Redo parameter changes", historyIndex + 1 < historyStates.size());
    auto safe = juce::Component::SafePointer<TurdPolishAudioProcessorEditor> (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetButton),
        [safe, userFiles, pinChoices, applyFactoryBase, applyUserBase, deleteUserBase,
         saveCurrent, importPreset, exportPreset, undo, redo] (int choice)
        {
            if (safe == nullptr || choice == 0) return;
            if (choice == saveCurrent) safe->savePresetToLibrary();
            else if (choice == importPreset) safe->choosePreset (false);
            else if (choice == exportPreset) safe->choosePreset (true);
            else if (choice == undo || choice == redo) safe->moveHistory (choice == undo ? -1 : 1);
            else if (choice >= 400)
            {
                const auto found = std::find_if (pinChoices.begin(), pinChoices.end(),
                    [choice] (const auto& item) { return item.menuId == choice; });
                if (found != pinChoices.end())
                    safe->processor.setPinnedPresetSlot (found->slot, found->id);
                safe->updatePresetView();
            }
            else if (choice >= applyFactoryBase && choice < applyUserBase)
            {
                if (safe->processor.applyFactoryPreset (choice - applyFactoryBase))
                {
                    safe->commitHistory();
                    safe->chainOverview.refresh();
                    safe->updatePresetView();
                }
                else safe->showReferenceStatus ("Finish the current recording or setup before changing the preset.");
            }
            else if (choice >= applyUserBase && choice < deleteUserBase)
            {
                const int index = choice - applyUserBase;
                if (juce::isPositiveAndBelow (index, (int) userFiles.size()))
                {
                    juce::String error;
                    if (safe->processor.applyUserPresetFile (userFiles[(size_t) index], error))
                    {
                        safe->commitHistory();
                        safe->chainOverview.refresh();
                        safe->analyzer.setResult (safe->processor.getLatestResult());
                        safe->updatePresetView();
                    }
                    else safe->showReferenceStatus (error.isNotEmpty() ? error
                        : "Finish the current recording or setup before changing the preset.");
                }
            }
            else if (choice >= deleteUserBase)
            {
                const int index = choice - deleteUserBase;
                if (juce::isPositiveAndBelow (index, (int) userFiles.size()))
                    safe->deleteUserPreset (userFiles[(size_t) index]);
            }
        });
}

void TurdPolishAudioProcessorEditor::selectModule (int index)
{
    selectedModule = juce::jlimit (0, (int) modules.size() - 1, index);
    analyzer.setActiveModule (selectedModule);
    meters.setActiveModule (selectedModule);
    chain.setSelected (selectedModule);
    effectsChain.setSelected (selectedModule);
    processingHeader.setToggleState (true, juce::dontSendNotification);
    updatePanelVisibility();
    if (getWidth() > 0)
    {
        resized();
        if (juce::isPositiveAndBelow (selectedModule, (int) modules.size()))
        {
            const auto& panel = *modules[(size_t) selectedModule];
            const int viewTop = consoleViewport.getViewPositionY();
            const int viewBottom = viewTop + consoleViewport.getHeight();
            const int overflow = panel.getBottom() - viewBottom;
            if (overflow > 48)
                consoleViewport.setViewPosition (0, juce::jlimit (0,
                    juce::jmax (0, consolePage.getHeight() - consoleViewport.getHeight()),
                    panel.getBottom() - consoleViewport.getHeight()));
            else if (panel.getY() < viewTop)
                consoleViewport.setViewPosition (0, panel.getY());
        }
    }
}

void TurdPolishAudioProcessorEditor::setCalibrateIdle()
{
    calibrateButton.setEnabled (true);
    calibrateButton.setButtonText ("Calibrate");
    calibrateButton.fill = kAccent;
    calibrateButton.onFill = kAccent;
    calibrateButton.textColour = kDark;
    calibrateButton.onTextColour = kDark;
    calibrateButton.repaint();
}

void TurdPolishAudioProcessorEditor::setCalibrateRecording()
{
    calibrateButton.setEnabled (true);
    calibrateButton.setButtonText (calTake == CalibrationTake::speech ? "Done" : "Stop & Use");
    calibrateButton.fill = kAmber;
    calibrateButton.onFill = kAmber;
    calibrateButton.textColour = kDark;
    calibrateButton.onTextColour = kDark;
    calibrateButton.repaint();
}

void TurdPolishAudioProcessorEditor::setCalibrateLoudChoice()
{
    setCalibrateIdle();
}

void TurdPolishAudioProcessorEditor::setCalibrateAnalyzing()
{
    calibrateButton.setEnabled (false);
    calibrateButton.setButtonText ("Analyzing...");
    calibrateButton.fill = kAmber;
    calibrateButton.onFill = kAmber;
    calibrateButton.textColour = kDark;
    calibrateButton.onTextColour = kDark;
    calibrateButton.repaint();
}

void TurdPolishAudioProcessorEditor::confirmReset()
{
    auto safe = juce::Component::SafePointer<TurdPolishAudioProcessorEditor> (this);
    juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::WarningIcon,
        "Reset sound settings?",
        "This resets sound controls, clears Reference Match and removes recorded calibration takes. "
        "Your learned noise profile and live mic mute stay unchanged. Undo history is cleared, so this action cannot be undone.",
        "Reset", "Cancel", this,
        juce::ModalCallbackFunction::create ([safe] (int choice)
        {
            if (safe != nullptr && choice == 1) safe->resetAllParameters();
        }));
}

void TurdPolishAudioProcessorEditor::resetAllParameters()
{
    processor.resetToDefaults();
    analyzer.refreshReference();
    historyStates.clear();
    pendingHistory = captureHistory();
    historyStates.push_back (pendingHistory);
    historyIndex = 0;
    resetFlashUntilMs = juce::Time::getMillisecondCounterHiRes() + 2200.0;
}

void TurdPolishAudioProcessorEditor::startStopCalibration()
{
    if (calPhase == CalPhase::idle || calPhase == CalPhase::loudChoice)
    {
        startGuidedCalibration();
    }
    else if (calPhase == CalPhase::recording)
    {
        if (processor.isCalRecording())
        {
            processor.requestCalibrationStop();
        }
        else if (processor.isCalibrationStartPending())
        {
            // Audio has not picked the take up yet: cancel it and go back to prep.
            processor.requestCalibrationStop();
            enterStepPrep (calTake);
        }
    }
}

void TurdPolishAudioProcessorEditor::startGuidedCalibration()
{
    resetFlashUntilMs = 0.0;
    calIsRecalibrate = false;
    calModalError.clear();
    analyzer.setFailureText ({});
    analyzer.setResult (nullptr);

    // A complete set of takes means the user is starting over; a partial set (for example
    // noise kept after a failed speech take) continues where it stopped.
    if (processor.hasCalibrationTake (CalibrationTake::noise)
        && processor.hasCalibrationTake (CalibrationTake::speech))
        processor.clearCalibrationTakes();

    if (! processor.hasCalibrationTake (CalibrationTake::noise))
        enterStepPrep (CalibrationTake::noise);
    else if (! processor.hasCalibrationTake (CalibrationTake::speech))
        enterStepPrep (CalibrationTake::speech);
    else
        enterStepPrep (CalibrationTake::loud);
}

void TurdPolishAudioProcessorEditor::enterStepPrep (CalibrationTake take, const juce::String& errorMessage)
{
    calTake = take;
    setCalibrationPhase (CalPhase::prep);
    calWaitTicks = 0;
    calCountdownEndMs = 0.0;
    calLastCountdownSec = 0;
    calModalError = errorMessage;
    setCalibrateIdle();
    analyzer.setGuided (GuidedPrompt {});
    updateCalibrationModal();
}

void TurdPolishAudioProcessorEditor::startStepCountdown()
{
    if (calPhase != CalPhase::prep)
        return;
    calModalError.clear();
    setCalibrationPhase (CalPhase::countdown);
    calCountdownEndMs = juce::Time::getMillisecondCounterHiRes() + kCalCountdownSeconds * 1000.0;
    calLastCountdownSec = (int) kCalCountdownSeconds;
    updateCalibrationModal();
}

void TurdPolishAudioProcessorEditor::skipCurrentStep()
{
    if (calPhase != CalPhase::prep && calPhase != CalPhase::countdown)
        return;
    if (calTake == CalibrationTake::noise)
    {
        if (! processor.hasCalibrationTake (CalibrationTake::noise))
            return;
        if (! processor.hasCalibrationTake (CalibrationTake::speech))
            enterStepPrep (CalibrationTake::speech);
        else
            enterLoudChoice();
    }
    else if (calTake == CalibrationTake::speech)
    {
        if (! processor.hasCalibrationTake (CalibrationTake::speech))
            return;
        if (processor.hasCalibrationTake (CalibrationTake::noise))
            enterLoudChoice();
        else
            enterStepPrep (CalibrationTake::noise);
    }
    else
    {
        // Skipping Step 3 keeps any existing loud take if one is already stored, otherwise clears it.
        if (! processor.hasCalibrationTake (CalibrationTake::loud))
            processor.clearCalibrationTake (CalibrationTake::loud);
        beginGuidedAnalysis (false);
    }
}

void TurdPolishAudioProcessorEditor::cancelGuidedCalibration()
{
    if (calPhase == CalPhase::analyzing)
        return;
    if (calPhase == CalPhase::recording && (processor.isCalRecording() || processor.isCalibrationStartPending()))
        processor.requestCalibrationStop();
    setCalibrationPhase (CalPhase::idle);
    calWaitTicks = 0;
    calCountdownEndMs = 0.0;
    calModalError.clear();
    analyzer.setGuided (GuidedPrompt {});
    setCalibrateIdle();
    updateCalibrationModal();
}

void TurdPolishAudioProcessorEditor::beginCalibrationTake (CalibrationTake take)
{
    calTake = take;
    setCalibrationPhase (CalPhase::recording);
    calWaitTicks = 0;
    calModalError.clear();
    analyzer.setFailureText ({});
    processor.requestCalibrationStart (take, true);
    setCalibrateRecording();
    showGuidedRecording();
    updateCalibrationModal();
}

void TurdPolishAudioProcessorEditor::showGuidedRecording()
{
    GuidedPrompt p;
    p.stage = calTake == CalibrationTake::noise ? GuidedPrompt::noise
            : calTake == CalibrationTake::speech ? GuidedPrompt::speech : GuidedPrompt::loud;
    p.progress = processor.isCalRecording() ? processor.getCalibrationProgress() : 0.0f;
    p.seconds = std::max (1, (int) std::round (processor.getCalibrationTargetSeconds (calTake, true)));
    if (calTake == CalibrationTake::noise)
    {
        p.step = "STEP 1 OF 3" + kDot + "ROOM NOISE";
        p.message = "Clickity-clack your keyboard and mouse" + kDash + "no talking! Same mic distance and gain as speech.";
    }
    else if (calTake == CalibrationTake::speech)
    {
        p.step = "STEP 2 OF 3" + kDot + "NORMAL SPEECH";
        p.message = "Read at your normal volume: " + kSpeechScript;
    }
    else
    {
        p.step = "STEP 3 OF 3" + kDot + "LOUD TAKE (OPTIONAL)";
        p.message = "Go all out! Shout, cheer, or laugh at the same distance" + kDash + "used only to fit compressor & limiter.";
    }
    analyzer.setGuided (p);
}

void TurdPolishAudioProcessorEditor::updateCalibrationModal()
{
    analysisHeader.setEnabled (calPhase != CalPhase::loudChoice);
    const bool canSkip = (calTake == CalibrationTake::loud)
                         || processor.hasCalibrationTake (calTake);
    const int target = std::max (1, (int) std::round (processor.getCalibrationTargetSeconds (calTake, true)));
    const float progress = processor.isCalRecording() ? processor.getCalibrationProgress() : 0.0f;
    int cdRemaining = 0;
    if (calPhase == CalPhase::countdown)
    {
        const double remMs = calCountdownEndMs - juce::Time::getMillisecondCounterHiRes();
        cdRemaining = std::max (1, (int) std::ceil (remMs / 1000.0));
    }

    CalibrationModal::Mode mode = CalibrationModal::Mode::hidden;
    switch (calPhase)
    {
        case CalPhase::prep:      mode = CalibrationModal::Mode::prep; break;
        case CalPhase::countdown: mode = CalibrationModal::Mode::countdown; break;
        case CalPhase::recording: mode = CalibrationModal::Mode::recording; break;
        case CalPhase::loudChoice: mode = CalibrationModal::Mode::takeManagement; break;
        case CalPhase::analyzing: mode = CalibrationModal::Mode::analyzing; break;
        case CalPhase::complete:  mode = CalibrationModal::Mode::complete; break;
        case CalPhase::idle:
        default:                  mode = CalibrationModal::Mode::hidden; break;
    }

    if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        const auto micInfo = processor.getStandaloneMicStatus();
        calModal.setMicrophoneInfo (micInfo.inputDevice.isNotEmpty() ? micInfo.inputDevice : juce::String ("Default microphone"),
                                    micInfo.availableMicCount > 1 || micInfo.action.isNotEmpty());
    }
    else
    {
        calModal.setMicrophoneInfo ({}, false);
    }
    if (calPhase == CalPhase::complete)
    {
        const double remSec = std::max (0.0, (calCompleteEndMs - juce::Time::getMillisecondCounterHiRes()) * 0.001);
        calModal.setCompletionInfo (calCompleteSubtitle, remSec, 10.0);
    }

    calModal.setState (mode, calTake, cdRemaining, progress, target, calModalError, canSkip, calIsRecalibrate);
    if (mode != CalibrationModal::Mode::hidden)
        calModal.toFront (false);
}

void TurdPolishAudioProcessorEditor::enterLoudChoice()
{
    setCalibrationPhase (CalPhase::loudChoice);
    calWaitTicks = 0;
    analyzer.setFailureText ({});
    analyzer.setLoudButtonLabels (processor.hasCalibrationTake (CalibrationTake::loud) ? "Retake Loud" : "Capture Loud",
                                  processor.hasCalibrationTake (CalibrationTake::loud) ? "Analyze With Loud" : "Skip Loud");
    GuidedPrompt p;
    p.stage = GuidedPrompt::loudChoice;
    p.step = "TAKES READY" + kDot + "OPTIONAL LOUD TAKE";
    p.message = "Noise and speech takes are stored. Add a loud take to fit the compressor and limiter, or analyze now.";
    analyzer.setGuided (p);
    setCalibrateLoudChoice();
    updateCalibrationModal();
}

void TurdPolishAudioProcessorEditor::handleGuidedAction (int action)
{
    if (calPhase != CalPhase::loudChoice)
        return;
    switch (action)
    {
        case AnalyzerCard::retakeNoise:
            processor.clearCalibrationTake (CalibrationTake::noise);
            enterStepPrep (CalibrationTake::noise);
            break;
        case AnalyzerCard::retakeSpeech:
            processor.clearCalibrationTake (CalibrationTake::speech);
            enterStepPrep (CalibrationTake::speech);
            break;
        case AnalyzerCard::captureLoud:
            processor.clearCalibrationTake (CalibrationTake::loud);
            enterStepPrep (CalibrationTake::loud);
            break;
        case AnalyzerCard::skipLoud:
            if (! processor.hasCalibrationTake (CalibrationTake::loud))
                processor.clearCalibrationTake (CalibrationTake::loud);
            beginGuidedAnalysis (false);
            break;
        default:
            break;
    }
}

void TurdPolishAudioProcessorEditor::beginGuidedAnalysis (bool reapplyReference)
{
    if (calPhase == CalPhase::analyzing || calPhase == CalPhase::recording || calPhase == CalPhase::countdown)
        return;
    if (! processor.hasCalibrationTakesForAnalysis())
    {
        analyzer.setFailureText ("Record the room noise and normal speech takes before calibrating.");
        return;
    }
    setCalibrationPhase (CalPhase::analyzing);
    calIsRecalibrate = reapplyReference;
    calWaitTicks = 0;
    calModalError.clear();
    analyzer.setFailureText ({});
    GuidedPrompt p;
    p.stage = GuidedPrompt::analyzing;
    p.step = reapplyReference ? "RECALIBRATING" + kDot + "STORED TAKES" : "ANALYZING TAKES";
    p.message = "Making your microphone sound dreamy...";
    analyzer.setGuided (p);
    setCalibrateAnalyzing();
    updateCalibrationModal();
    if (! processor.startCalibrationAnalysis (reapplyReference))
    {
        setCalibrationPhase (CalPhase::idle);
        analyzer.setGuided (GuidedPrompt {});
        setCalibrateIdle();
        updateCalibrationModal();
        analyzer.setFailureText ("Calibration failed: could not start the analysis. Try again.");
    }
}

juce::String mfui::calibrationCompletionFeedback (const turdpolish::CalibrationResult& result)
{
    if (! result.valid)
        return "Calibration did not complete. Check the mic input and try again.";
    if (! result.hasMeasuredLevels)
        return "Calibration saved. Try Before/After to hear the result.";
    if (result.speechTake.clipped)
        return "Speech peak " + juce::String (result.speechTake.peakDb, 1)
             + " dBFS. Lower gain, then recalibrate.";
    if (result.noiseTake.clipped)
        return "Noise peak " + juce::String (result.noiseTake.peakDb, 1)
             + " dBFS. Check gain, then retake noise.";
    if (result.snrDb < 12.0f)
        return "SNR " + juce::String (result.snrDb, 1)
             + " dB. Move closer or reduce room noise.";

    const bool hasNoiseProfile = std::any_of (result.noisePsd.begin(), result.noisePsd.end(),
        [] (float value) { return std::isfinite (value) && value > 0.0f; });
    if (! hasNoiseProfile)
        return "Noise profile unavailable. Retake 2 s of room noise.";
    if (std::abs (result.pauseFloorDb - result.noiseFloorDb) > 6.0f)
        return "Room noise changed. Keep mic distance and gain steady.";
    if (! result.usedLoudTake && result.dynamicSpreadDb > 18.0f)
        return "Speech varied. An optional loud take may help compression.";

    return "Calibration saved. SNR " + juce::String (result.snrDb, 1) + " dB. Try Before/After.";
}

void TurdPolishAudioProcessorEditor::dismissCalibrationComplete()
{
    if (calPhase != CalPhase::complete)
        return;
    calCompleteEndMs = 0.0;
    calCompleteSubtitle.clear();
    setCalibrationPhase (CalPhase::idle);
    updateCalibrationModal();
}

void TurdPolishAudioProcessorEditor::finishGuidedAnalysis()
{
    const bool reapply = processor.hasRetainedReference();
    calIsRecalibrate = false;
    calWaitTicks = 0;
    calModalError.clear();
    setCalibrateIdle();
    analyzer.setGuided (GuidedPrompt {});
    auto result = processor.collectCalibrationAnalysis();
    const double now = juce::Time::getMillisecondCounterHiRes();
    if (result != nullptr && result->valid)
    {
        sessionBar.markCalibrationSession();
        analyzer.setFailureText ({});
        analyzer.setResult (result);
        referenceStatus = reapply ? "Recalibrated. Reference Match was re-applied."
                                  : calibrationCompletionFeedback (*result);
        referenceStatusUntil = now + 10000.0;
        calCompleteSubtitle = referenceStatus;
        if (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
        {
            const auto micInfo = processor.getStandaloneMicStatus();
            if (micInfo.message.isNotEmpty())
                calCompleteSubtitle += "\n" + micInfo.message;
        }
        calCompleteEndMs = now + 10000.0;
        setCalibrationPhase (CalPhase::complete);
        updateCalibrationModal();
    }
    else
    {
        setCalibrationPhase (CalPhase::idle);
        updateCalibrationModal();
        analyzer.setResult (nullptr);
        const juce::String why = (result != nullptr && ! result->error.empty())
                                     ? juce::String (result->error)
                                     : juce::String ("analysis failed");
        analyzer.setFailureText ("Calibration failed: " + why);
    }
    if (result != nullptr && result->valid)
    {
        setAnalysisExpanded (false);
        consoleViewport.setViewPosition (0, 0);
    }
    else
    {
        setAnalysisExpanded (true);
        revealPanel (analysisHeader, analyzer.getHeight());
    }
    analyzer.refreshReference();
}

void TurdPolishAudioProcessorEditor::failCalibrationTake (const juce::String& message, bool toLoudChoice)
{
    calWaitTicks = 0;
    if (toLoudChoice)
    {
        enterStepPrep (CalibrationTake::loud, message);
    }
    else
    {
        enterStepPrep (calTake, message);
    }
}

void TurdPolishAudioProcessorEditor::timerCallback()
{
    const double now = juce::Time::getMillisecondCounterHiRes();
    pollHistory (now);
    if (muteMicAttachment != nullptr && now >= nextMicStatusRefresh)
    {
        updateMicStatus();
        nextMicStatusRefresh = now + 250.0;
    }
    auto& apvts = processor.getAPVTS();
    if (presetFlashUntil > 0 && now >= presetFlashUntil)
    {
        presetFlashUntil = 0;
        updatePresetView();
    }

    juce::String matchStatus;
    if (processor.collectReferenceMatch (matchStatus))
    {
        analyzer.refreshReference();
        referenceStatus = matchStatus;
        referenceStatusUntil = now + 8000;
    }
    const bool calBusy = calPhase == CalPhase::prep || calPhase == CalPhase::countdown
                         || calPhase == CalPhase::recording || calPhase == CalPhase::analyzing
                         || calPhase == CalPhase::complete
                         || processor.isCalRecording() || processor.isCalibrationStartPending()
                         || processor.isCalibrationAnalysisRunning();
    if (calPhase == CalPhase::idle && ! calBusy && ! processor.isSessionRecording()
        && ! processor.isSessionImportBusy() && ! quickTestCaptureActive
        && processor.consumeAutoCalibrationRequest())
    {
        startGuidedCalibration();
    }
    if (referenceCaptureDeadline > 0.0)
    {
        if (! processor.isSessionStartPending() && ! processor.isSessionRecording())
        {
            referenceCaptureDeadline = 0.0;
            if (processor.startCapturedSessionImport())
                referenceAfterImport = true;
            else
                showReferenceStatus ("No voice sample captured. Check the mic input and try again.");
        }
        else if (now >= referenceCaptureDeadline)
        {
            processor.requestSessionStop();
            referenceCaptureDeadline = 0.0;
            showReferenceStatus ("The recording did not finish. Check the mic input and try again.");
        }
    }

    if (quickTestCaptureActive)
    {
        if (processor.isSessionRecording())
            sessionBar.setQuickTestState (SessionBar::QuickTestState::recording);

        if (quickTestCaptureDeadline > 0.0 && now >= quickTestCaptureDeadline)
        {
            processor.requestSessionStop();
            quickTestCaptureActive = false;
            quickTestCaptureDeadline = 0.0;
            sessionBar.setQuickTestState (SessionBar::QuickTestState::ready);
            sessionBar.setStatus ("The mic test timed out. Check the input route and try again.", true);
        }
        else if (! processor.isSessionStartPending() && ! processor.isSessionRecording())
        {
            quickTestCaptureActive = false;
            quickTestCaptureDeadline = 0.0;
            if (processor.startCapturedSessionImport())
            {
                quickTestAfterImport = true;
                sessionBar.setQuickTestState (SessionBar::QuickTestState::processing);
                sessionBar.setStatus ("Preparing the Before and After clips...", false, 30000.0);
            }
            else
            {
                sessionBar.setQuickTestState (SessionBar::QuickTestState::ready);
                const bool tooShort = processor.getSessionRecordedSamples() < processor.getSessionSampleRate();
                sessionBar.setStatus (tooShort
                    ? "Speak for at least one second to make a voice test."
                    : "Could not prepare the voice test. Please try again.", true);
            }
        }
    }

    juce::String importStatus;
    bool importOk = false;
    if (processor.collectSessionImport (importStatus, importOk))
    {
        const bool quickTestResult = std::exchange (quickTestAfterImport, false);
        if (quickTestResult)
        {
            sessionBar.setQuickTestState (SessionBar::QuickTestState::ready);
            sessionBar.setStatus (importOk
                ? "Voice test ready. Choose Before or After, then press Play."
                : importStatus, ! importOk);
        }
        else
        {
            showReferenceStatus (importStatus);
            const bool continueToReference = std::exchange (referenceAfterImport, false);
            if (importOk && continueToReference)
            {
                if (processor.hasReferenceSource())
                    chooseReference();
                else
                    showReferenceStatus ("Reference Match needs a voice sample at 24 kHz or higher.");
            }
        }
    }

    const bool sourceBusy = referenceCaptureDeadline > 0.0 || quickTestCaptureActive
                            || processor.isSessionImportBusy();
    const bool referenceBusy = processor.isReferenceMatchRunning();
    const bool hasSource = processor.hasReferenceSource();
    const bool calibrated = processor.hasSavedCalibration();
    const bool referenceAvailable = ! calBusy && ! sourceBusy && ! referenceBusy && (hasSource || calibrated);
    const juce::String referenceTip =
        calBusy ? "Finish calibration before starting Reference Match."
        : sourceBusy ? "Wait for the voice sample to finish recording or loading."
        : referenceBusy ? "Reference Match is analyzing the reference audio."
        : hasSource ? "Compare this raw mic session with a reference voice recording."
        : calibrated ? "Record a short voice sample or load a saved raw WAV. Your mic setup is already saved."
        : "Set up mic or use Load WAV to add a raw mic recording before matching a reference.";
    referenceButton.setEnabled (referenceAvailable);
    referenceButton.setTooltip (referenceTip);
    referenceUnavailable.setTooltip (referenceTip);
    referenceUnavailable.setVisible (! referenceAvailable && analysisHeader.getToggleState());
    sessionBar.setLoadEnabled (! calBusy && ! sourceBusy && ! referenceBusy);
    sessionBar.setQuickTestEnabled (! calBusy && ! sourceBusy && ! referenceBusy
                                    && ! processor.isSessionRecording() && ! processor.isSessionStartPending()
                                    && ! processor.hasPendingCalibrationResult());
    presetButton.setEnabled (! sourceBusy);
    resetButton.setEnabled (! sourceBusy);
    if (! calBusy) calibrateButton.setEnabled (! sourceBusy);

    updatePresetView();
    juce::String calibrationSummary;
    if (const auto result = processor.getLatestResult(); result != nullptr && result->valid && result->hasMeasuredLevels)
    {
        const auto* amount = processor.getAPVTS().getRawParameterValue (pid::referenceAmount);
        const bool refActive = processor.hasReferenceMatch()
            && processor.getAPVTS().getRawParameterValue (pid::referenceBypass)->load() < 0.5f;
        calibrationSummary = "Noise " + juce::String (result->noiseFloorDb, 1) + " dBFS"
            + kDot + "Speech " + juce::String (result->speechLevelDb, 1) + " dBFS"
            + kDot + "SNR " + juce::String (result->snrDb, 1) + " dB"
            + kDot + (processor.hasReferenceMatch()
                ? "Reference Match " + juce::String (amount != nullptr ? amount->load() : 0.0f, 0)
                    + "%" + (refActive ? " active" : " bypassed")
                : juce::String ("Reference Match not set"));
    }
    else
        calibrationSummary = processor.hasSavedCalibration() ? "Restored params only" + kDot + "New takes needed to recalibrate"
                                                              : "Calibrate to measure noise floor and speech level";
    analysisHeader.setCollapsedSummary (calibrationSummary);
    const bool hasTakes = processor.hasCalibrationTakesForAnalysis();
    const bool anyTakes = processor.hasCalibrationTake (CalibrationTake::noise)
        || processor.hasCalibrationTake (CalibrationTake::speech)
        || processor.hasCalibrationTake (CalibrationTake::loud);
    if (calibrationTakesWerePresent && ! anyTakes && calPhase == CalPhase::idle)
        calibrationTakesInvalidated = true;
    if (anyTakes)
        calibrationTakesInvalidated = false;
    calibrationTakesWerePresent = anyTakes;
    recalibrateButton.setEnabled (hasTakes && ! calBusy
                                  && ! referenceBusy && ! sourceBusy
                                  && (calPhase == CalPhase::idle || calPhase == CalPhase::loudChoice));
    recalibrateButton.setVisible (true);
    recalibrateButton.setButtonText ("Recalibrate");
    recalibrateButton.setTooltip (hasTakes
        ? "Calibration takes are in memory for this session. Re-run analysis without recording again."
        : "Calibration takes live in memory only. A state load, sample-rate change, or Reset clears them. Stored calibration parameters remain available, and new takes are needed to recalibrate.");

    // Session bar UI (session adoption/render happens on the message thread).
    sessionBar.refresh();

    // Re-render the processed side of the session shortly after any parameter change
    // so auditioning while tweaking stays in sync with the live chain. The render runs on a
    // background thread; finished results are adopted here and stale jobs are discarded.
    {
        if (! processor.isSessionRefreshRunning() && processor.hasPendingSessionRefresh())
            processor.collectSessionRefresh();

        const uint64_t sig = computeParameterSignature (processor);
        if (sig != paramSignature) analyzer.refreshReference();
        if (processor.hasSession() && ! processor.isSessionRecording() && ! sourceBusy)
        {
            if (sig != paramSignature)
            {
                paramSignature = sig;
                paramDirtyAtMs = now;
            }
            if (paramDirtyAtMs > 0.0 && now - paramDirtyAtMs >= 180.0
                && ! processor.isSessionRefreshRunning())
            {
                if (processor.startSessionRefresh())
                    paramDirtyAtMs = 0.0;
            }
        }
        else
        {
            paramSignature = sig;
            if (! processor.hasSession())
                paramDirtyAtMs = 0.0;
        }
    }

    const bool rec = processor.isCalRecording();

    // ---- guided calibration flow: prep -> countdown -> take -> next step -> analyzing ----
    if (calPhase == CalPhase::prep)
    {
        // Modal is waiting for Ready / Skip / Cancel.
    }
    else if (calPhase == CalPhase::countdown)
    {
        const double remMs = calCountdownEndMs - now;
        if (remMs <= 0.0)
        {
            beginCalibrationTake (calTake);
        }
        else
        {
            const int sec = std::max (1, (int) std::ceil (remMs / 1000.0));
            if (sec != calLastCountdownSec)
            {
                calLastCountdownSec = sec;
                updateCalibrationModal();
            }
        }
    }
    else if (calPhase == CalPhase::recording)
    {
        if (rec || processor.isCalibrationStartPending())
        {
            calWaitTicks = 0;
            showGuidedRecording();
            updateCalibrationModal();
        }
        else if (processor.isAnalysisReady())
        {
            calWaitTicks = 0;
            juce::String error;
            const bool stored = processor.storeCalibrationTake (calTake, &error);
            if (! stored)
            {
                failCalibrationTake (error, calTake == CalibrationTake::loud);
            }
            else if (calTake == CalibrationTake::noise)
            {
                if (! processor.hasCalibrationTake (CalibrationTake::speech))
                    enterStepPrep (CalibrationTake::speech);
                else
                    enterLoudChoice();
            }
            else if (calTake == CalibrationTake::speech)
            {
                if (! processor.hasCalibrationTake (CalibrationTake::noise))
                    enterStepPrep (CalibrationTake::noise);
                else
                    enterLoudChoice();
            }
            else
            {
                setCalibrationPhase (CalPhase::idle);
                beginGuidedAnalysis (false);
            }
        }
        else if (++calWaitTicks >= 3)
        {
            failCalibrationTake ("No audio was captured - check the input device and try again.", false);
        }
    }
    else if (calPhase == CalPhase::analyzing)
    {
        if (processor.hasPendingCalibrationResult() && ! processor.isCalibrationAnalysisRunning())
            finishGuidedAnalysis();
        else
            calModal.repaint();
    }
    else if (calPhase == CalPhase::complete)
    {
        if (now >= calCompleteEndMs)
            dismissCalibrationComplete();
        else
        {
            updateCalibrationModal();
            calModal.repaint();
        }
    }
    else
    {
        // A take captured by the processor before the editor existed (or left over from a
        // previous editor instance): pick it up rather than showing idle.
        if (rec || processor.isCalibrationStartPending() || processor.isAnalysisReady())
        {
            setCalibrationPhase (CalPhase::recording);
            calTake = processor.getActiveCalibrationTake();
            calWaitTicks = 0;
            showGuidedRecording();
            setCalibrateRecording();
            updateCalibrationModal();
        }
        else if (processor.hasPendingCalibrationResult() && ! processor.isCalibrationAnalysisRunning())
        {
            setCalibrationPhase (CalPhase::analyzing);
            analyzer.setGuided (GuidedPrompt {});
            finishGuidedAnalysis();
        }
        else if (analyzer.isShowing())
        {
            analyzer.tickLive();
        }
    }

    const bool before = apvts.getRawParameterValue (pid::compareDry)->load() > 0.5f;
    if (before != beforeState || before != analyzer.isBefore())
    {
        beforeState = before;
        analyzer.setCompareBefore (before);
    }

    const float inDb = processor.getInputLevelDb();
    const float outDb = processor.getOutputLevelDb();
    const bool sessionPlaying = processor.isSessionPlaying();
    const bool liveBypassed = apvts.getRawParameterValue (pid::liveBypass)->load() > 0.5f;
    const float gr = (liveBypassed || sessionPlaying) ? 0.0f
        : processor.getCompGrDb() + processor.getDeEssGrDb() + processor.getLimiterGrDb();
    meters.setState (inDb, outDb, gr, processor.getIntegratedLoudness(), processor.getTruePeak());
    meters.setActiveModule (selectedModule);
    meters.setInputGuidance (processor.isInputSilent() && ! sessionPlaying && ! micStatus.inputMuted,
                             processor.supportsStandalone());
    chain.refreshEnabledStates();
    const bool canInsertMore = chain.hasUninsertedModules();
    const auto addFill = canInsertMore ? kAmberBg : kInset;
    const auto addBorder = canInsertMore ? kAccent : kCardBorder;
    const auto addInk = canInsertMore ? kAccent : kTextDim;
    if (chainAddButton.fill != addFill || chainAddButton.border != addBorder
        || chainAddButton.textColour != addInk)
    {
        chainAddButton.fill = addFill;
        chainAddButton.border = addBorder;
        chainAddButton.textColour = addInk;
        chainAddButton.repaint();
    }
    const auto currentChainParams = processor.getDisplayedChainParams();
    const bool customChainOrder = resolveModuleOrder (currentChainParams.modulePositions,
        currentChainParams.chainOrder) != defaultModuleOrder;
    const auto orderText = customChainOrder ? juce::String ("ORDER !") : juce::String ("ORDER");
    if (chainOrderButton.getButtonText() != orderText)
    {
        chainOrderButton.setButtonText (orderText);
        chainOrderButton.textColour = customChainOrder ? kAccent : kTextSoft;
        chainOrderButton.border = customChainOrder ? kAmberBorder : kCardBorder;
        chainOrderButton.setTooltip (customChainOrder
            ? "Custom order changes how processors interact. Reset the chain to the recommended signal path."
            : "Review the signal order. Reset restores the recommended signal path.");
        chainOrderButton.repaint();
        chainResetButton.border = customChainOrder ? kAmberBorder : kCardBorder;
        chainResetButton.textColour = customChainOrder ? kAccent : kTextSoft;
        chainResetButton.repaint();
    }
    chainOverview.refresh();
    effectsChain.refreshEnabledStates();

    // footer
    const double sampleRate = processor.getCurrentSampleRate();
    const double latencyMs = sampleRate > 0.0
        ? processor.getLatencySamples() * 1000.0 / sampleRate : 0.0;
    const juce::String leftText = juce::String (sampleRate / 1000.0, 1) + " kHz" + kDot
        + (processor.getTotalNumInputChannels() == 1 ? "Mono" : "Stereo") + " -> "
        + (processor.getTotalNumOutputChannels() >= 2 ? "Stereo" : "Mono") + kDot
        + juce::String (latencyMs, 1) + " ms" + kDot
        + (hasTakes ? "Takes in RAM" : processor.hasSavedCalibration() ? "Restored params only" : "No calibration yet");
    juce::String rightText;
    juce::Colour rc = kAccent;
    if (referenceCaptureDeadline > 0.0)
    {
        rightText = "Recording your voice for Reference Match"
                  + kDot + juce::String ((int) std::round (processor.getSessionRecordProgress() * 100.0f)) + "%";
        rc = kAmber;
    }
    else if (processor.isSessionImportBusy())
    {
        rightText = "Preparing your raw mic session...";
        rc = kAmber;
    }
    else if (processor.isReferenceMatchRunning())
    {
        rightText = "Analyzing reference...";
        rc = kAmber;
    }
    else if (referenceStatusUntil > now)
    {
        rightText = referenceStatus;
        rc = kAccent;
    }
    else if (resetFlashUntilMs > now)
    {
        rightText = "Defaults restored";
        rc = kTextSoft;
    }
    else if (processor.isInputSilent() && ! sessionPlaying
             && micStatus.action.isEmpty() && ! micStatus.inputMuted)
    {
        rightText = "No input signal";
        rc = kAmber;
    }
    else if (processor.isSessionRecording())
    {
        rightText = "Session recording" + kDot + "press Stop when done";
        rc = kAmber;
    }
    else if (sessionPlaying)
    {
        const bool matched = before && apvts.getRawParameterValue (pid::compareMatch)->load() > 0.5f;
        rightText = "Session" + kDot + (before ? (matched ? "Before raw (level matched)" : "Before raw")
                                               : (matched ? "After processed (level matched)" : "After processed"));
        rc = before ? kAmber : kAccent;
    }
    else if (calPhase == CalPhase::prep)
    {
        rightText = calTake == CalibrationTake::noise ? "Step 1" + kDot + "Ready to record room noise"
                  : calTake == CalibrationTake::speech ? "Step 2" + kDot + "Ready to read the script"
                  : "Step 3" + kDot + "Optional loud take";
        rc = kAmber;
    }
    else if (calPhase == CalPhase::countdown)
    {
        rightText = "Starting in " + juce::String (std::max (1, calLastCountdownSec)) + "...";
        rc = kAmber;
    }
    else if (calPhase == CalPhase::recording)
    {
        rightText = calTake == CalibrationTake::noise ? "Room noise take" + kDot + "clickity-clack"
                  : calTake == CalibrationTake::speech ? "Speech take" + kDot + "read the script"
                  : "Loud take" + kDot + "show excitement";
        rc = kAmber;
    }
    else if (calPhase == CalPhase::loudChoice)
    {
        rightText = "Takes ready" + kDot + "add a loud take or analyze";
        rc = kAmber;
    }
    else if (calPhase == CalPhase::analyzing)
    {
        rightText = "Making your microphone sound dreamy...";
        rc = kAccent;
    }
    else if (calPhase == CalPhase::complete)
    {
        rightText = "Your radio voice is ready.";
        rc = kStatusOk;
    }
    else if (liveBypassed)
    {
        rightText = "Live processing bypassed";
        rc = kAmber;
    }
    else
    {
        rightText = "Live processing active";
        rc = kAccent;
    }
    footer.setTexts (leftText, rightText, rc, calibrationTakesInvalidated);
}

void TurdPolishAudioProcessorEditor::updateMicStatus()
{
    const auto status = processor.getStandaloneMicStatus();
    if (processor.wrapperType != juce::AudioProcessor::wrapperType_Standalone)
    {
        const auto hostRoute = juce::String::fromUTF8 ("Host input \xE2\x86\x92 Plugin output");
        micStatusLabel.setText (hostRoute, juce::dontSendNotification);
        micStatusLabel.setTitle ("Audio input and output devices are selected by the plugin host.");
        micStatusLabel.setTooltip (micStatusLabel.getTitle());
        return;
    }
    const auto* output = processor.getAPVTS().getRawParameterValue (pid::monitorEnabled);
    const bool muted = status.inputMuted || output->load() < 0.5f;
    const bool needsAction = status.action.isNotEmpty();
    const auto text = needsAction ? status.action : juce::String (muted ? "Muted" : "Live");
    if (muteMicButton.getToggleState() == (muted || needsAction) && muteMicButton.getButtonText() == text
        && micStatus.message == status.message
        && micStatus.action == status.action && micStatus.inputMuted == status.inputMuted
        && micStatus.inputDevice == status.inputDevice && micStatus.outputDevice == status.outputDevice)
        return;

    micStatus = status;
    muteMicButton.setButtonText (text);
    muteMicButton.setTitle (needsAction ? text : juce::String (muted ? "Muted. Click to unmute." : "Live. Click to mute."));
    muteMicButton.setToggleState (muted || needsAction, juce::dontSendNotification);
    muteMicButton.glyph = ConsoleButton::Glyph::liveMuted;
    const auto route = "Input: " + status.inputDevice + "  /  Output: " + status.outputDevice;
    const bool showRoute = status.inputDevice.isNotEmpty() && status.outputDevice.isNotEmpty();
    const auto detail = showRoute ? route + (status.message.isNotEmpty() ? "\n" + status.message : juce::String())
                                  : status.message;
    muteMicButton.setTooltip (needsAction ? status.message
        : juce::String (muted ? "Click to unmute the microphone." : "Click to mute the microphone.")
            + (detail.isNotEmpty() ? "\n" + detail : juce::String()));
    const auto visibleStatus = showRoute
        ? fitDevicePair (status.inputDevice, status.outputDevice, micStatusLabel.getFont(),
                         (float) micStatusLabel.getWidth() - 26.0f)
        : status.message;
    micStatusLabel.setText (visibleStatus, juce::dontSendNotification);
    micStatusLabel.setTitle (detail);
    micStatusLabel.setTooltip (detail);
    micCheckButton.setTooltip ("Open Signal Check. " + detail);
    resized();
}

void TurdPolishAudioProcessorEditor::updatePresetView()
{
    auto name = processor.getActivePresetName();
    const bool modified = processor.isActivePresetModified();
    presetButton.setButtonText ("Preset: " + name);
    presetButton.textRightInset = 16.0f;
    presetButton.setTooltip ("Active preset: " + name + (modified ? kDot + "Modified" : juce::String())
        + "\nOpen the unified factory and user preset pool. Save a modified factory preset as a user preset.");
    presetModifiedBadge.setVisible (modified);
    const auto pinned = processor.getPinnedPresetSlots();
    for (int slot = 0; slot < (int) pinnedPresetButtons.size(); ++slot)
    {
        const auto& id = pinned[(size_t) slot];
        juce::String presetName = "Preset unavailable";
        if (id.startsWith ("factory:"))
        {
            const int index = id.substring (8).getIntValue();
            if (juce::isPositiveAndBelow (index, (int) factoryPresets().size()))
                presetName = factoryPresets()[(size_t) index].name;
        }
        else if (id.startsWith ("user:"))
        {
            const juce::File file (id.substring (5));
            if (file.existsAsFile()) presetName = file.getFileNameWithoutExtension();
        }

        auto& button = pinnedPresetButtons[(size_t) slot];
        const bool active = id == processor.getActivePresetId();
        button.setButtonText (presetName);
        button.setTitle ("Quick switch slot " + juce::String (slot + 1) + ": " + presetName);
        button.fill = active ? kAmberBg : kControl;
        button.border = active ? kAmberBorder : kCardBorder;
        button.textColour = active ? kAmber : kTextSoft;
        button.setTooltip ("Quick switch slot " + juce::String (slot + 1) + ": " + presetName
            + "\nClick to apply. Use the preset menu to change this slot.");
        button.setVisible (true);
        button.repaint();
    }
    const auto& apvts = processor.getAPVTS();
    auto enabled = [&apvts] (const char* id)
    {
        const auto* value = apvts.getRawParameterValue (id);
        return value != nullptr && value->load() > 0.5f;
    };
    const std::pair<const char*, const char*> effects[] = {
        { pid::gateEnabled, "Gate" }, { pid::nrEnabled, "Noise reduction" },
        { pid::eqEnabled, "EQ" }, { pid::dynamicEqEnabled, "Dynamic EQ" },
        { pid::compEnabled, "Compressor" }, { pid::deessEnabled, "De-esser" },
        { pid::riderEnabled, "Gain rider" }, { pid::plosiveEnabled, "Plosive filter" },
        { pid::clickEnabled, "De-click" }, { pid::clarityEnabled, "Clarity" },
        { pid::echoEnabled, "Room echo reduction" }, { pid::pitchEnabled, "Pitch correction" },
        { pid::fxEnabled, "Voice FX" }, { pid::reverbEnabled, "Reverb" },
        { pid::singingEnabled, "Singing effect" }, { pid::limiterEnabled, "Limiter" }
    };
    juce::String active;
    for (const auto& effect : effects)
        if (enabled (effect.first))
        {
            if (active.isNotEmpty()) active += kDot;
            active += effect.second;
        }
    presetStatus.setStatus (name, active);
    int enabledCount = 0;
    juce::String shortEffects;
    for (const auto& effect : effects)
        if (enabled (effect.first))
        {
            ++enabledCount;
            if (enabledCount <= 3)
            {
                if (shortEffects.isNotEmpty()) shortEffects += kDot;
                shortEffects += effect.second;
            }
        }
    const auto compactSummary = enabledCount == 0 ? juce::String ("No processors enabled")
        : juce::String (enabledCount) + " active" + kDot + shortEffects
            + (enabledCount > 3 ? " + " + juce::String (enabledCount - 3) : juce::String());
    processingHeader.setCollapsedSummary (compactSummary);
    muteMicButton.setVisible (muteMicAttachment != nullptr);
    micCheckButton.setVisible (muteMicAttachment != nullptr);
    if (processor.supportsStandalone()) shortcutsButton.setVisible (true);
}

void TurdPolishAudioProcessorEditor::applyPinnedPresetSlot (int slot)
{
    const auto pinned = processor.getPinnedPresetSlots();
    if (! juce::isPositiveAndBelow (slot, (int) pinned.size())) return;
    juce::String error;
    if (! processor.applyPresetId (pinned[(size_t) slot], error))
    {
        showReferenceStatus (error.isNotEmpty() ? error
            : "Finish the current recording or setup before changing the preset.");
        return;
    }
    commitHistory();
    chain.refreshEnabledStates();
    analyzer.setResult (processor.getLatestResult());
    updatePresetView();
}

void TurdPolishAudioProcessorEditor::updatePanelVisibility()
{
    const bool showAnalysis = analysisHeader.getToggleState();
    const bool showProcessing = processingHeader.getToggleState();
    analyzer.setVisible (showAnalysis);
    referenceButton.setVisible (showAnalysis);
    referenceUnavailable.setVisible (showAnalysis && ! referenceButton.isEnabled());
    chain.setVisible (showProcessing);
    chainRailFrame.setVisible (showProcessing);
    chainRailTitle.setVisible (false);
    chainOrderButton.setVisible (showProcessing);
    chainAddButton.setVisible (showProcessing);
    chainGlobalButton.setVisible (showProcessing);
    chainResetButton.setVisible (showProcessing);
    chainViewport.setVisible (showProcessing);
    chainOverview.setVisible (false);
    effectsChain.setVisible (false);
    for (int i = 0; i < (int) modules.size(); ++i)
        modules[(size_t) i]->setVisible (showProcessing && i == selectedModule);
}

void TurdPolishAudioProcessorEditor::setAnalysisExpanded (bool expanded)
{
    analysisHeader.setToggleState (expanded || calPhase == CalPhase::loudChoice, juce::dontSendNotification);
    updatePanelVisibility();
    if (getWidth() > 0) resized();
}

void TurdPolishAudioProcessorEditor::revealPanel (const DisclosureButton& header, int belowHeader)
{
    const int viewTop = consoleViewport.getViewPositionY();
    const int viewHeight = consoleViewport.getHeight();
    const int requestedBottom = header.getBottom() + belowHeader + 10;
    if (header.getY() < viewTop || requestedBottom > viewTop + viewHeight)
        consoleViewport.setViewPosition (0, juce::jmax (0,
            juce::jmin (header.getY() - 10, requestedBottom - viewHeight)));
}

void TurdPolishAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBg);
    const auto topBand = juce::Rectangle<float> (0.0f, 0.0f, (float) getWidth(), 48.0f);
    const auto lowerBand = juce::Rectangle<float> (0.0f, 48.0f, (float) getWidth(), 38.0f);
    g.setColour (kCard);
    g.fillRect (topBand);
    g.setColour (juce::Colour::fromRGB (0x15, 0x18, 0x1e));
    g.fillRect (lowerBand);
    g.setColour (kCardBorder);
    g.drawHorizontalLine (47, 0.0f, (float) getWidth());
    g.drawHorizontalLine (85, 0.0f, (float) getWidth());

    const auto logo = juce::Rectangle<float> (16.0f, 8.0f, 32.0f, 32.0f);
    const auto logoImage = juce::ImageCache::getFromMemory (BinaryData::TurdPolishLogo_png,
                                                            BinaryData::TurdPolishLogo_pngSize);
    if (logoImage.isValid())
    {
        juce::Graphics::ScopedSaveState clipState (g);
        juce::Path clip;
        clip.addEllipse (logo);
        g.reduceClipRegion (clip);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (logoImage, logo, juce::RectanglePlacement::fillDestination);
    }
    else
    {
        g.setColour (kAccent);
        g.fillEllipse (logo);
    }
    g.setFont (makeFont ("Segoe UI", 16.0f, true, -0.01f));
    g.setColour (kText);
    g.drawText ("TurdPolish", 56, 5, 118, 21, juce::Justification::centredLeft, false);
    g.setFont (capsFont (8.0f));
    g.setColour (kTextDim);
    g.drawText ("VOICE CONSOLE" + kDot
                    + juce::String (turdpolish::updates::formatReleaseVersionForDisplay (TURDPOLISH_BUILD_VERSION)),
                56, 25, 118, 13, juce::Justification::centredLeft, false);

    g.setColour (kCardBorder);
    g.drawVerticalLine (180, 7.0f, 35.0f);
    if (presetButton.isVisible() && ! pinnedPresetButtons.empty())
    {
        g.drawVerticalLine (presetButton.getX() - 8, 53.0f, 79.0f);
        const auto& lastSlot = pinnedPresetButtons.back();
        if (lastSlot.isVisible())
            g.drawVerticalLine (lastSlot.getRight() + 8, 53.0f, 79.0f);
    }
    if (micCheckButton.isVisible())
        g.drawVerticalLine (micCheckButton.getX() - 8, 53.0f, 79.0f);
}

void TurdPolishAudioProcessorEditor::ConsolePage::paint (juce::Graphics& g)
{
    g.fillAll (kBg);
    if (owner.processingHeader.getToggleState() && owner.chainRailFrame.isVisible())
    {
        const auto headerB = owner.processingHeader.getBounds();
        const auto rackB = juce::Rectangle<int> (
            headerB.getX(), headerB.getY(),
            headerB.getWidth(), owner.chainRailFrame.getBottom() - headerB.getY());
        if (! rackB.isEmpty())
        {
            g.setColour (kCard);
            g.fillRoundedRectangle (rackB.toFloat(), kCardRadius);
            g.setColour (kCardBorder);
            g.drawRoundedRectangle (rackB.toFloat().reduced (0.5f), kCardRadius, 1.0f);
        }
    }
}

void TurdPolishAudioProcessorEditor::resized()
{
    const auto window = getLocalBounds();
    calModal.setBounds (window);

    constexpr int sessionHeight = 232, analyzerHeight = 190, meterHeight = 104;
    constexpr int gap = 6, sectionHeight = 30, bottomPadding = 8, footerHeight = 26;
    constexpr int headerHeight = 86, contentGap = 10;
    const bool showAnalysis = analysisHeader.getToggleState();
    const bool showProcessing = processingHeader.getToggleState() && ! modules.empty();
    const int viewportHeight = juce::jmax (0, window.getHeight() - headerHeight - contentGap - footerHeight);
    const int fixedContentHeight = meterHeight + sessionHeight + sectionHeight + 3 * gap
                                 + (showAnalysis ? analyzerHeight + sectionHeight + 2 * gap : 0);
    const int minimumInspectorHeight = showProcessing
        ? modules[(size_t) selectedModule]->getMinimumHeight() : 0;
    constexpr int chainStripHeight = 52;
    const int processorHeight = showProcessing
        ? chainStripHeight + gap + juce::jmax (minimumInspectorHeight,
              viewportHeight - fixedContentHeight - bottomPadding - chainStripHeight - gap) : 0;
    const int minimumHeight = fixedContentHeight + processorHeight + bottomPadding;
    const int pageHeight = juce::jmax (minimumHeight, viewportHeight);

    const int scrollY = consoleViewport.getViewPositionY();
    const int gutter = pageHeight > viewportHeight ? consoleViewport.getScrollBarThickness() : 0;
    consoleViewport.setBounds (0, headerHeight + contentGap, window.getWidth(), viewportHeight);
    footer.setBounds (window.withTop (window.getBottom() - footerHeight));
    consolePage.setSize (juce::jmax (0, window.getWidth() - gutter), pageHeight);
    consoleViewport.setViewPosition (0, juce::jlimit (0, pageHeight - viewportHeight, scrollY));

    auto area = consolePage.getLocalBounds();
    const int width = area.getWidth();
    const bool compact = window.getWidth() < 1000;
    const int topY = 9, headerBtnH = 30, rowY = 52, routeRowHeight = 28;

    int right = window.getWidth() - 16;
    const int bypassW = compact ? 84 : 112;
    sessionBar.getHeaderBypassControl().setButtonText (compact ? "Bypass" : "Live Bypass");
    sessionBar.getHeaderBypassControl().setBounds (right - bypassW, topY, bypassW, headerBtnH);
    sessionBar.getHeaderBypassControl().fontSize = 12.0f;
    sessionBar.getHeaderBypassControl().radius = 6.0f;
    sessionBar.getHeaderBypassControl().glyph = ConsoleButton::Glyph::liveBypass;
    right -= bypassW + 8;
    auto& monitorControl = sessionBar.getHeaderMonitorControl();
    const int monitorW = compact ? 82 : 112;
    monitorControl.setButtonText (processor.wrapperType == juce::AudioProcessor::wrapperType_Standalone
        ? (compact ? "Local" : "Local Monitor") : (compact ? "Live" : "Live Monitor"));
    monitorControl.setBounds (right - monitorW, topY, monitorW, headerBtnH);
    right -= monitorW + 8;
    const int recalW = compact ? 82 : 88;
    recalibrateButton.setBounds (right - recalW, topY, recalW, headerBtnH);
    recalibrateButton.fontSize = compact ? 10.0f : 11.0f;
    recalibrateButton.radius = 6.0f;
    right -= recalW + 8;
    const int calW = compact ? 76 : 88;
    calibrateButton.setBounds (right - calW, topY, calW, headerBtnH);
    calibrateButton.fontSize = compact ? 10.0f : 11.0f;
    calibrateButton.radius = 6.0f;

    muteMicButton.setVisible (muteMicAttachment != nullptr);
    if (muteMicAttachment != nullptr)
    {
        muteMicButton.setBounds (188, topY + 1, 116, 28);
        muteMicButton.fontSize = 9.0f;
        muteMicButton.radius = 14.0f;
    }

    utilityButton.setBounds (muteMicAttachment != nullptr ? 312 : 188, topY, 82, headerBtnH);
    utilityButton.setVisible (true);
    utilityButton.fontSize = 10.5f;
    utilityButton.radius = 6.0f;

    int utilityRight = window.getWidth() - 14;
    resetButton.setButtonText ("Reset");
    const int resetW = compact ? 44 : 50;
    resetButton.setBounds (utilityRight - resetW, rowY, resetW, routeRowHeight);
    resetButton.fontSize = compact ? 8.5f : 9.5f;
    resetButton.radius = 4.0f;
    resetButton.setVisible (true);
    utilityRight -= resetW + (compact ? 4 : 6);

    helpButton.setButtonText ("Help");
    const int helpW = compact ? 42 : 48;
    helpButton.setBounds (utilityRight - helpW, rowY, helpW, routeRowHeight);
    helpButton.fontSize = compact ? 8.5f : 9.5f;
    helpButton.radius = 4.0f;
    helpButton.setVisible (true);
    utilityRight -= helpW + (compact ? 4 : 6);

    shortcutsButton.setButtonText ("Shortcuts");
    const int shortcutsW = compact ? 72 : 80;
    shortcutsButton.setBounds (utilityRight - shortcutsW, rowY, shortcutsW, routeRowHeight);
    shortcutsButton.fontSize = compact ? 8.5f : 9.5f;
    shortcutsButton.radius = 4.0f;
    shortcutsButton.setVisible (processor.supportsStandalone());
    if (shortcutsButton.isVisible())
        utilityRight -= shortcutsW + (compact ? 4 : 6);

    if (micCheckButton.isVisible())
    {
        const int checkW = compact ? 64 : 88;
        micCheckButton.setButtonText (compact ? "Signal" : "Signal Check");
        micCheckButton.setBounds (utilityRight - checkW, rowY, checkW, routeRowHeight);
        micCheckButton.fontSize = compact ? 8.5f : 9.5f;
        micCheckButton.radius = 4.0f;
        utilityRight -= checkW + (compact ? 4 : 6);
    }
    else
        micCheckButton.setVisible (false);

    const int routeW = compact ? juce::jlimit (148, 166, 148 + (window.getWidth() - 800) / 10) : 236;
    micStatusLabel.setBounds (14, rowY, routeW, routeRowHeight);
    micStatusLabel.setVisible (true);
    micStatusLabel.setFont (makeFont ("Segoe UI", 13.0f, false));
    if (micStatus.inputDevice.isNotEmpty() && micStatus.outputDevice.isNotEmpty())
        micStatusLabel.setText (fitDevicePair (micStatus.inputDevice, micStatus.outputDevice,
            micStatusLabel.getFont(), (float) routeW - 26.0f), juce::dontSendNotification);
    int x = 14 + routeW + 6;

    const auto activePresetName = processor.getActivePresetName();
    const bool presetIsModified = processor.isActivePresetModified();
    const float presetTextWidth = juce::GlyphArrangement::getStringWidth (
        uiFont (compact ? 9.0f : 9.5f, presetButton.bold, presetButton.kerning),
        "Preset: " + activePresetName);
    const int presetMinimumWidth = compact ? 132 : 136;
    const int presetMaximumWidth = compact ? 176 : 210;
    const int presetW = juce::jlimit (presetMinimumWidth, presetMaximumWidth,
        juce::roundToInt (presetTextWidth + (presetIsModified ? 80.0f : 30.0f)));
    presetButton.setBounds (x, rowY, presetW, routeRowHeight);
    presetButton.fontSize = compact ? 9.0f : 9.5f;
    presetButton.radius = 6.0f;
    presetButton.glyph = ConsoleButton::Glyph::dropdown;
    presetButton.setButtonText ("Preset: " + activePresetName);
    presetButton.textRightInset = presetIsModified ? 68.0f : 16.0f;
    presetModifiedBadge.setBounds (x + presetW - 64, rowY + 5, 44, 18);
    presetModifiedBadge.setVisible (presetIsModified);
    x += presetW + 6;
    for (size_t slot = 0; slot < pinnedPresetButtons.size(); ++slot)
    {
        auto& button = pinnedPresetButtons[slot];
        auto& saveButton = pinnedPresetSaveButtons[slot];
        const float slotTextWidth = juce::GlyphArrangement::getStringWidth (
            uiFont (compact ? 9.0f : 9.5f, button.bold, button.kerning), button.getButtonText());
        const int slotW = juce::jlimit (72, 108, juce::roundToInt (slotTextWidth + 52.0f));
        button.setBounds (x, rowY, slotW, routeRowHeight);
        button.fontSize = compact ? 9.0f : 9.5f;
        button.radius = 5.0f;
        button.textRightInset = 25.0f;
        button.setVisible (true);
        saveButton.setBounds (x + slotW - 23, rowY + 2, 22, 24);
        saveButton.setVisible (true);
        x += slotW + 4;
    }
    area.reduce (14, 0);

    sessionBar.setBounds (area.removeFromTop (sessionHeight));
    area.removeFromTop (gap);
    meters.setBounds (area.removeFromTop (meterHeight));
    area.removeFromTop (gap);

    if (showAnalysis)
    {
        auto analysisRow = area.removeFromTop (sectionHeight);
        analysisRow.removeFromTop (0);
        referenceButton.setBounds (analysisRow.removeFromRight (128));
        referenceUnavailable.setBounds (referenceButton.getBounds());
        analysisRow.removeFromRight (gap);
        analysisHeader.setBounds (analysisRow);
        analysisHeader.setButtonText ("Reference Match and Live Scope");
        analysisHeader.setToggleState (true, juce::dontSendNotification);
        area.removeFromTop (gap);
        analyzer.setBounds (area.removeFromTop (analyzerHeight));
        area.removeFromTop (gap);
    }
    else
    {
        analysisHeader.setBounds (0, 0, 0, 0);
        referenceButton.setBounds (0, 0, 0, 0);
        referenceUnavailable.setBounds (0, 0, 0, 0);
    }
    analysisHeader.setVisible (showAnalysis);

    auto processingRow = area.removeFromTop (sectionHeight);
    area.removeFromTop (gap);
    if (showProcessing)
    {
        auto processors = area.removeFromTop (processorHeight);
        const auto chainBounds = processors.removeFromTop (chainStripHeight);
        chainRailFrame.setBounds (chainBounds);
        chainRailTitle.setBounds (0, 0, 0, 0);
        constexpr int actionGap = 6;
        const int addSize = 28, resetW = 54, orderW = 70, globalW = 68;
        const int actionWidth = addSize + globalW + orderW + resetW + actionGap * 3;
        chainResetButton.setBounds (chainBounds.getRight() - resetW - 8, chainBounds.getY() + 10, resetW, 30);
        chainOrderButton.setBounds (chainResetButton.getX() - actionGap - orderW, chainBounds.getY() + 10, orderW, 30);
        chainGlobalButton.setBounds (chainOrderButton.getX() - actionGap - globalW, chainBounds.getY() + 10, globalW, 30);
        chainAddButton.setBounds (chainGlobalButton.getX() - actionGap - addSize, chainBounds.getY() + 11, addSize, addSize);
        const auto chainBody = chainBounds.withTrimmedLeft (1).withTrimmedRight (actionWidth + 8 + actionGap)
                                      .withTrimmedTop (1).withTrimmedBottom (1);
        chainViewport.setBounds (chainBody);
        chain.setSize (juce::jmax (0, chain.getContentWidth()), chain.getContentHeight());
        chain.scrollSelectionIntoView();
        processors.removeFromTop (gap);
        for (auto& m : modules)
            m->setBounds (processors);
    }
    else
    {
        chainAddButton.setBounds (0, 0, 0, 0);
        chainViewport.setBounds (0, 0, 0, 0);
        chainOverview.setBounds (0, 0, 0, 0);
    }
    processingHeader.setBounds (processingRow);
}

