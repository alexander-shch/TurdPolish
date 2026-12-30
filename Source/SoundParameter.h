#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <cstdint>
#include <cstring>

namespace turdpolish
{
/** Keeps the value and write revision together so a Sound can conditionally write
    a parameter without overwriting an overlapping host edit. Metadata is supplied
    by the existing JUCE parameter, preserving its host-facing representation. */
class SoundParameter final : public juce::RangedAudioParameter
{
public:
    explicit SoundParameter (std::unique_ptr<juce::RangedAudioParameter> definition)
        : RangedAudioParameter (juce::ParameterID { definition->paramID, definition->getVersionHint() },
                                definition->name,
                                juce::AudioProcessorParameterWithIDAttributes().withLabel (definition->label)),
          metadata (std::move (definition)), state (pack (0, metadata->getDefaultValue()))
    {
        static_assert (std::atomic<uint64_t>::is_always_lock_free);
    }

    uint64_t snapshot() const noexcept { return state.load (std::memory_order_acquire); }

    // expected was captured for every Sound parameter before any gestures or
    // notifications. Any intervening write, even to the same value, prevents this CAS.
    bool setSoundValueNotifyingHost (uint64_t expected, float normalised)
    {
        normalised = canonicalValue (normalised);
        const auto desired = pack ((uint32_t) (expected >> 32) + 1, normalised);
        if (! state.compare_exchange_strong (expected, desired, std::memory_order_acq_rel))
            return false;
        sendValueChangedMessageToListeners (normalised);
        return true;
    }

    float getValue() const override { return unpack (snapshot()); }
    void setValue (float normalised) override
    {
        normalised = canonicalValue (normalised);
        auto previous = snapshot();
        while (! state.compare_exchange_weak (previous,
                   pack ((uint32_t) (previous >> 32) + 1, normalised), std::memory_order_acq_rel)) {}
    }

    float getDefaultValue() const override { return metadata->getDefaultValue(); }
    const juce::NormalisableRange<float>& getNormalisableRange() const override
    {
        return metadata->getNormalisableRange();
    }
    juce::String getText (float value, int length) const override { return metadata->getText (value, length); }
    float getValueForText (const juce::String& text) const override { return metadata->getValueForText (text); }
    int getNumSteps() const override { return metadata->getNumSteps(); }
    bool isDiscrete() const override { return metadata->isDiscrete(); }
    bool isBoolean() const override { return metadata->isBoolean(); }

private:
    float canonicalValue (float normalised) const noexcept
    {
        return metadata->isBoolean() ? normalised : convertTo0to1 (convertFrom0to1 (normalised));
    }

    static uint64_t pack (uint32_t revision, float value) noexcept
    {
        uint32_t bits;
        std::memcpy (&bits, &value, sizeof (bits));
        return ((uint64_t) revision << 32) | bits;
    }
    static float unpack (uint64_t value) noexcept
    {
        const auto bits = (uint32_t) value;
        float result;
        std::memcpy (&result, &bits, sizeof (result));
        return result;
    }

    std::unique_ptr<juce::RangedAudioParameter> metadata;
    std::atomic<uint64_t> state;
};
}
