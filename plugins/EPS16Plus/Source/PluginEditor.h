#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "NativePopups.h"

struct Art;
class EpsEditor final : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer
{
public:
    explicit EpsEditor (EpsProcessor&); ~EpsEditor() override;
    void paint (juce::Graphics&) override; void paintOverChildren (juce::Graphics&) override; void resized() override; bool keyPressed (const juce::KeyPress&) override; bool keyStateChanged (bool) override; void mouseDown (const juce::MouseEvent&) override;
    bool isInterestedInFileDrag (const juce::StringArray&) override { return true; } void filesDropped (const juce::StringArray&, int, int) override; void fileDragEnter (const juce::StringArray&, int, int) override { dropping = true; repaint(); } void fileDragExit (const juce::StringArray&) override { dropping = false; repaint(); }

    void press (const juce::String& id);          // any button, by name
    void showPage (int page, int editPage = -1); void browse(); void sampleMenu(); void soundMenu();
    void report (bool ok, const juce::String& error);
    enum Page { perform, editing, effects, tracks, utilities };
    EpsProcessor& proc; int page = perform, editPage = 4, field = 0;
    juce::SharedResourcePointer<Art> art;
private:
    struct Face; std::unique_ptr<Face> face; juce::Image back; bool dropping = false; std::unique_ptr<nativepopups::OwnedFileChooser> chooser; std::array<int, 128> typed {};
    void timerCallback() override;
};
