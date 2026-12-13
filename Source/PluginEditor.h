#pragma once

#include <memory>
#include "PluginProcessor.h"

class MainPanel;

//==============================================================================
// Thin resizable shell. All widgets live in MainPanel, which is laid out on a
// fixed 780 x 500 grid and scaled to whatever size the host window has.
//==============================================================================
class StageWideEditor : public juce::AudioProcessorEditor
{
public:
    explicit StageWideEditor (StageWideProcessor&);
    ~StageWideEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth  = 780;
    static constexpr int baseHeight = 500;

private:
    std::unique_ptr<MainPanel> panel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StageWideEditor)
};
