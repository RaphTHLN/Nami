#pragma once

#include "plugin/PluginProcessor.h"

namespace nami
{
class NamiEditor final : public juce::AudioProcessorEditor
{
public:
    explicit NamiEditor(NamiProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override {}

private:
    NamiProcessor& processor;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NamiEditor)
};
} // namespace nami
