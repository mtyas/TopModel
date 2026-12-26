#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include "DSP/VoiceManager.h"
#include "Presets/PresetManager.h"
#include "Midi/MidiLearnManager.h"
#include "Midi/MpeInput.h"
#include "Tuning/NoteTuning.h"
#include "UI/ABCompare.h"

#if __has_include(<clap-juce-extensions/clap-juce-extensions.h>)
#include <clap-juce-extensions/clap-juce-extensions.h>
#define HAS_CLAP_EXTENSIONS 1
#else
#define HAS_CLAP_EXTENSIONS 0
#endif

// Every parameter the audio thread reads; the pointers are looked up once, in the constructor
#define MODELKEYS_RAW_PARAMS(X) \
    X(exciterType) X(hardness) X(contactPos) X(stiffness) X(bowSpeed) X(bowForce) \
    X(strikeClick) X(rosinGrit) X(particleDensity) X(particleScatter) X(resonatorType) X(decayTime) \
    X(brightness) X(inharmonicity) X(damperRelease) X(pitchDropAmount) X(pitchDropDecay) X(beatingBloom) \
    X(materialBalance) X(bodyType) X(bodySize) X(bodyResonance) X(bodyMix) X(pickupType) \
    X(pickupPos) X(pickupDrive) X(pickupTone) X(preampMode) X(preampDrive) X(preampTone) \
    X(preampLevel) X(chorusTremoloMode) X(chorusRate) X(chorusDepth) X(chorusMix) X(reverbType) \
    X(reverbSize) X(reverbDamp) X(reverbMix) X(polyphony) X(masterGain) \
    X(rollRate) X(strumTime) X(inputMode) X(inputLevel) X(mpe) X(mpeBend) X(bendRange) X(aftertouch) \
    X(morphTo) X(morph) X(prepObject) X(prepAmount) X(prepPos) \
    X(delaySync) X(modShape) X(modChance) X(flutterDepth) X(flutterRate)

namespace ModelKeys
{
    class PluginProcessor : public juce::AudioProcessor
#if HAS_CLAP_EXTENSIONS
                           , public clap_juce_extensions::clap_properties
#endif
    {
    public:
        PluginProcessor();
        ~PluginProcessor() override;

        void prepareToPlay(double sampleRate, int samplesPerBlock) override;
        void releaseResources() override;

        bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

        void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

        juce::AudioProcessorEditor* createEditor() override;
        bool hasEditor() const override;

        const juce::String getName() const override;

        bool acceptsMidi() const override;
        bool producesMidi() const override;
        bool isMidiEffect() const override;
        double getTailLengthSeconds() const override;

        int getNumPrograms() override;
        int getCurrentProgram() override;
        void setCurrentProgram(int index) override;
        const juce::String getProgramName(int index) override;
        void changeProgramName(int index, const juce::String& newName) override;

        void getStateInformation(juce::MemoryBlock& destData) override;
        void setStateInformation(const void* data, int sizeInBytes) override;

        juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
        int editorWidth = 1240, editorHeight = 820; // of the window, saved with the project

        juce::UndoManager& getUndoManager() noexcept { return undoManager; }
        /** Takes back the last change. Changes made with the controls are only recorded a moment later, so record them first */
        bool undoLastChange() { apvts.copyState(); return undoManager.undo(); }
        ABCompare& getABCompare() noexcept { return abCompare; }
        PresetManager& getPresetManager() noexcept { return presetManager; }
        MidiLearnManager& getMidiLearnManager() noexcept { return midiLearnManager; }
        VoiceManager& getVoiceManager() noexcept { return voiceManager; }
        NoteTuning& getTuning() noexcept { return tuning; }
        bool hasAudioInput() const { return getBusCount(true) > 0 && getBus(true, 0)->isEnabled(); }
        /** A recording for the body (see BodyRecording); part of projects, presets and undo. Empty text removes it */
        static const juce::Identifier bodyRecordingId, bodyRecordingNameId;
        void setBodyRecording(const juce::String& data, const juce::String& name);
        juce::String getBodyRecordingName() const { return apvts.state.getProperty(bodyRecordingNameId).toString(); }

        // What is in the lists, by the parameter's value. (GrownChoice: the preamps are shown in another order)
        static juce::StringArray getPreampNames(), getShapeNames(), getSyncNames();
        struct SyncTime { const char* name; double beats; };
        static constexpr std::array<SyncTime, 15> syncTimes { {
            { "Not synced", 0.0 }, { "1/32", 0.125 }, { "1/16 triplet", 1.0 / 6.0 }, { "1/16", 0.25 }, { "1/16 dotted", 0.375 }, { "1/8 triplet", 1.0 / 3.0 },
            { "1/8", 0.5 }, { "1/8 dotted", 0.75 }, { "1/4 triplet", 2.0 / 3.0 }, { "1/4", 1.0 }, { "1/4 dotted", 1.5 }, { "1/2 triplet", 4.0 / 3.0 },
            { "1/2", 2.0 }, { "1/2 dotted", 3.0 }, { "1/1", 4.0 } } };
        /** Seconds, or 0 when the delay is not synced. */
        static float syncedDelay(int choice, double bpm);
        double getTempo() const noexcept { return tempo.load(std::memory_order_relaxed); }

        void projectChanged() { updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true)); }

        float getMeterLevelL() const noexcept { return meterL.load(); }
        float getMeterLevelR() const noexcept { return meterR.load(); }

        // Keyboard note tracking for GUI display
        juce::MidiKeyboardState& getKeyboardState() noexcept { return keyboardState; }

    private:
        // Undo, presets and projects change the recording in the state; the knobs reshape it a few times a second
        struct BodyRecordingLoader : juce::ValueTree::Listener, juce::Timer
        {
            explicit BodyRecordingLoader(PluginProcessor& p) : owner(p) { owner.apvts.state.addListener(this); }
            ~BodyRecordingLoader() override { owner.apvts.state.removeListener(this); }
            void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier& id) override { if (id == bodyRecordingId) load(); }
            void valueTreeRedirected(juce::ValueTree&) override { load(); }
            void timerCallback() override { followKnobs(); }
            void load();
            void followKnobs();
            PluginProcessor& owner;
        };

        static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

        struct RawParams
        {
            #define MODELKEYS_DECLARE(id) std::atomic<float>* id = nullptr;
            MODELKEYS_RAW_PARAMS(MODELKEYS_DECLARE)
            #undef MODELKEYS_DECLARE
        };
        RawParams raw;

        juce::UndoManager undoManager;
        juce::AudioProcessorValueTreeState apvts;
        VoiceManager voiceManager;
        BodyRecordingLoader bodyRecordingLoader { *this };
        PresetManager presetManager;
        MidiLearnManager midiLearnManager;
        ABCompare abCompare { *this, { MidiLearnManager::xmlTag } };
        juce::MidiKeyboardState keyboardState;
        MpeInput mpe;
        NoteTuning tuning;
        std::vector<float> inputMono;
        std::atomic<double> tempo { 120.0 }; // of the song; the last known one while the DAW doesn't say

        std::atomic<float> meterL { 0.0f };
        std::atomic<float> meterR { 0.0f };

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluginProcessor)
    };
}
