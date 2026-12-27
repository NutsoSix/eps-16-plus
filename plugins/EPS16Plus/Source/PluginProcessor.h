#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
#include "Library.h"

class EpsProcessor final : public juce::AudioProcessor, private juce::Timer, private juce::AudioProcessorValueTreeState::Listener
{
public:
    EpsProcessor(); ~EpsProcessor() override;
    const juce::String getName() const override { return "EPS-16 PLUS"; }
    bool acceptsMidi() const override { return true; } bool producesMidi() const override { return false; } bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return 1; } int getCurrentProgram() override { return 0; } void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; } void changeProgramName (int, const juce::String&) override {}
    void prepareToPlay (double, int) override; void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool hasEditor() const override { return true; } juce::AudioProcessorEditor* createEditor() override;
    void getStateInformation (juce::MemoryBlock&) override; void setStateInformation (const void*, int) override;

    // ---- everything below: message thread ----
    juce::AudioProcessorValueTreeState apvts; eps::Engine engine;
    float raw (const juce::String& id) const { return apvts.getRawParameterValue (id)->load(); }
    void set (const juce::String& id, float value);
    int track() const { return (int) raw ("track"); }
    static juce::String tid (const char* p, int t) { return "t" + juce::String (t + 1) + "_" + p; }

    eps::InstPtr instrument (int t) const { return inst[(size_t) t]; }
    std::shared_ptr<const eps::SeqBank> bank() const { return seqs; }
    int waveIndex (int t) const { return wsSel[(size_t) t]; } void selectWave (int t, int i);
    void load (int t, eps::InstPtr, bool undoable = true); void loadFactory (int t, const juce::String& name); void step (int direction);
    void edit (int t, const std::function<bool (eps::Instrument&)>&, const char* mergeKey = nullptr);     // copy, change, hand over
    void editBank (const std::function<bool (eps::SeqBank&)>&, const char* mergeKey = nullptr);
    void undo(); bool canUndo() const { return ! undos.empty(); }

    void playButton(); void recordButton(); void sampleButton(); bool sampling() const { return engine.sampleState == eps::Engine::sRecording || engine.sampleState == eps::Engine::sArmed; }
    void selectEffect (int fx, int variation);
    juce::String effectName (int fx) const; juce::StringArray variationNames (int fx) const; int variation = 0;
    struct FxInfo { juce::String name; int lo = 0, hi = 127; }; std::vector<FxInfo> effectParams (int fx) const;
    bool hasRom() const { return rom != nullptr; } juce::String romWhere; bool loadRom (const juce::File&, juce::String& error); static juce::File romFolder(); static juce::File userFolder();

    bool openDisk (const juce::File&, juce::String& error); const disk::Image* diskImage() const { return image.get(); } juce::String diskName;
    bool importFiles (const juce::StringArray&, juce::String& error); bool loadDiskItem (int index, juce::String& error); std::vector<eps::DiskItem> diskList;
    bool saveUser (juce::String& error); void newInstrument();

    void say (const juce::String& s) { message = s; messageAt = juce::Time::getMillisecondCounter(); } juce::String message; juce::uint32 messageAt = 0;
    std::atomic<int> revision { 0 };          // goes up whenever sounds, sequences or effects change
    void finishLoading();                      // wait for the start-up sounds (tests, offline)
    int editorW = 1280;

private:
    static BusesProperties buses();
    struct Undo { std::array<eps::InstPtr, eps::kTracks> inst; std::shared_ptr<const eps::SeqBank> seqs; juce::String key; };
    void timerCallback() override; void parameterChanged (const juce::String&, float) override;
    void remember (const char* key); void send (int t); void sendBank(); void applyRom (std::shared_ptr<const eps::EffectRom>); void findRom(); void takeSample();
    std::array<eps::InstPtr, eps::kTracks> inst; std::array<int, eps::kTracks> wsSel {}; std::shared_ptr<const eps::SeqBank> seqs; std::array<bool, eps::kTracks> dirty {}; bool dirtyBank = false;
    std::vector<Undo> undos; juce::uint32 undoTime = 0;
    std::shared_ptr<const eps::EffectRom> rom; std::unique_ptr<disk::Image> image;
    std::thread starter; std::atomic<bool> started { false }; bool installed = false, restoring = false; std::atomic<int> fxWanted { -1 };
    std::vector<std::atomic<float>*> pv; std::array<std::array<std::atomic<float>*, 14>, eps::kTracks> tv {}; std::array<std::atomic<float>*, 20> fv {}; std::vector<eps::Midi> midi;
    std::vector<std::array<int, 2>> fxRange; std::array<std::array<std::array<int, 2>, 20>, 16> ranges {};
    juce::CriticalSection stateLock;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EpsProcessor)
};
