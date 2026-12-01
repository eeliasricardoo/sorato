#pragma once

#include "PluginProcessor.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <memory>
#include <optional>

namespace sorato
{

/** A browser that only ever shows our own single page (the embedded UI, or the Vite dev server). */
class SinglePageBrowser : public juce::WebBrowserComponent
{
public:
    using juce::WebBrowserComponent::WebBrowserComponent;

    bool pageAboutToLoad (const juce::String& newURL) override;

    juce::String devUrl;
};

/** The plugin window: a web view that shows the React UI and talks to the processor. */
class SoratoEditor : public juce::AudioProcessorEditor,
                     private juce::ChangeListener,
                     private juce::Timer
{
public:
    explicit SoratoEditor (SoratoProcessor&);
    ~SoratoEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    std::optional<juce::WebBrowserComponent::Resource> getResource (const juce::String& url) const;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;
    void browseForFile();

    SoratoProcessor& processor;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::String devUrl;

    uint32_t lastMask = 0xffffffffu;
    float lastPlayhead = -2.0f;
    int lastStep = -2;
    float lastHostBpm = -1.0f;

    SinglePageBrowser web;   // declared last: its options capture `this`

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SoratoEditor)
};

} // namespace sorato
