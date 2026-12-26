#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace ModelKeys
{
    namespace
    {
        /** A list of choices that has grown since it was first released. The DAW records automation as a place between 0 and 1,
            so the first choices keep the places they always had and the new ones go in between. `order`: which choice is at each place */
        class GrownChoice : public juce::AudioParameterChoice
        {
        public:
            GrownChoice(const juce::ParameterID& id, const juce::String& name, const juce::StringArray& names, int first, std::vector<int> order)
                : juce::AudioParameterChoice(id, name, names, first), range(makeRange(std::move(order))), start(range.convertTo0to1(static_cast<float>(first))) {}

            const juce::NormalisableRange<float>& getNormalisableRange() const override { return range; }

        private:
            float getDefaultValue() const override { return start; }

            static juce::NormalisableRange<float> makeRange(std::vector<int> order)
            {
                const float last = static_cast<float>(order.size()) - 1.0f;
                std::vector<float> places(order.size());
                for (size_t i = 0; i < order.size(); ++i)
                    places[static_cast<size_t>(order[i])] = static_cast<float>(i) / last;
                juce::NormalisableRange<float> r(0.0f, last,
                    [order](float, float end, float v) { return static_cast<float>(order[static_cast<size_t>(juce::roundToInt(juce::jlimit(0.0f, 1.0f, v) * end))]); },
                    [places](float, float end, float v) { return places[static_cast<size_t>(juce::roundToInt(juce::jlimit(0.0f, end, v)))]; },
                    [](float from, float to, float v) { return static_cast<float>(juce::roundToInt(juce::jlimit(from, to, v))); });
                r.interval = 1.0f;
                return r;
            }

            const juce::NormalisableRange<float> range;
            const float start;
        };
    }

    juce::StringArray PluginProcessor::getPreampNames() { return { "Clean", "Warm Tube", "Analog Tape", "Transformer", "Diodes", "Germanium", "Console" }; }
    juce::StringArray PluginProcessor::getShapeNames() { return { "Sine", "Triangle", "Ramp", "Pulse", "Wander (random)", "Steps (random)" }; }
    juce::StringArray PluginProcessor::getSyncNames()
    {
        juce::StringArray names;
        for (const auto& s : syncTimes) names.add(s.name);
        return names;
    }

    float PluginProcessor::syncedDelay(int choice, double bpm)
    {
        if (choice <= 0 || choice >= static_cast<int>(syncTimes.size()))
            return 0.0f;
        double seconds = syncTimes[static_cast<size_t>(choice)].beats * 60.0 / juce::jlimit(20.0, 400.0, bpm);
        while (seconds > ChorusTremolo::longestDelay) seconds *= 0.5; // still in time
        return static_cast<float>(seconds);
    }

    juce::AudioProcessorValueTreeState::ParameterLayout PluginProcessor::createParameterLayout()
    {
        std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

        // Exciter Parameters
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { "exciterType", 1 }, "Exciter Type",
            juce::StringArray { "Strike", "Pluck", "Bow", "Noise" }, 0));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "hardness", 1 }, "Exciter Hardness",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "contactPos", 1 }, "Contact Position",
            juce::NormalisableRange<float>(0.02f, 0.98f, 0.01f), 0.2f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "stiffness", 1 }, "Exciter Stiffness",
            juce::NormalisableRange<float>(0.05f, 0.95f, 0.01f), 0.5f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "bowSpeed", 1 }, "Bow Speed",
            juce::NormalisableRange<float>(0.05f, 2.0f, 0.01f), 0.5f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "bowForce", 1 }, "Bow Force",
            juce::NormalisableRange<float>(0.05f, 2.0f, 0.01f), 0.5f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "strikeClick", 1 }, "Mallet / Contact Click",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.35f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "rosinGrit", 1 }, "Rosin Bite / Grit",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.35f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "particleDensity", 1 }, "Particle Density",
            juce::NormalisableRange<float>(0.02f, 1.0f, 0.01f), 0.6f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "particleScatter", 1 }, "Particle Scatter",
            juce::NormalisableRange<float>(1.0f, 150.0f, 0.5f, 0.5f), 25.0f));

        // Resonator Parameters
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { "resonatorType", 1 }, "Resonator Type",
            juce::StringArray { "String", "Clamped Tine", "Free Bar", "Membrane", "Plate", "Clamped Reed", "Steel Pan" }, 0));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "decayTime", 1 }, "Decay Time",
            juce::NormalisableRange<float>(0.05f, 12.0f, 0.05f, 0.4f), 3.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "brightness", 1 }, "Brightness",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.65f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "inharmonicity", 1 }, "Inharmonicity",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.1f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "damperRelease", 1 }, "Damper / Release",
            juce::NormalisableRange<float>(0.05f, 1.0f, 0.01f), 0.35f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "pitchDropAmount", 1 }, "Pitch Drop Depth",
            juce::NormalisableRange<float>(0.0f, 24.0f, 0.1f), 7.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "pitchDropDecay", 1 }, "Pitch Drop Decay",
            juce::NormalisableRange<float>(5.0f, 500.0f, 1.0f, 0.4f), 60.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "beatingBloom", 1 }, "Beating / Bloom",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.3f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "materialBalance", 1 }, "Material Balance / Damping",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));

        // Body Parameters
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { "bodyType", 1 }, "Body Type",
            juce::StringArray { "Off", "Acoustic Guitar", "Piano Soundboard", "Violin Body", "Rhodes Tonebar", "Drum Shell", "Wurli Reed Bar", "Harp Soundbox", "Marimba Resonator", "Steel Drum Barrel" }, 1));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "bodySize", 1 }, "Body Size",
            juce::NormalisableRange<float>(0.5f, 2.0f, 0.01f), 1.0f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "bodyResonance", 1 }, "Body Resonance",
            juce::NormalisableRange<float>(0.1f, 1.0f, 0.01f), 0.6f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "bodyMix", 1 }, "Body Mix",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.7f));

        // Pickup Parameters
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { "pickupType", 1 }, "Pickup Type",
            juce::StringArray { "Electromagnetic", "Piezo", "Microphone", "Electrostatic", "Clavinet Dual-Coil" }, 0));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "pickupPos", 1 }, "Pickup Position",
            juce::NormalisableRange<float>(0.02f, 0.98f, 0.01f), 0.85f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "pickupDrive", 1 }, "Pickup Drive / Bark",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.3f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "pickupTone", 1 }, "Pickup Tone",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.6f));

        // Preamp FX
        params.push_back(std::make_unique<GrownChoice>(
            juce::ParameterID { "preampMode", 1 }, "Preamp Mode", getPreampNames(), 1, std::vector<int> { 0, 3, 6, 1, 5, 4, 2 }));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "preampDrive", 1 }, "Preamp Drive",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.15f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "preampTone", 1 }, "Preamp Tone",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.6f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "preampLevel", 1 }, "Preamp Level",
            juce::NormalisableRange<float>(0.0f, 2.0f, 0.01f), 1.0f));

        // Modulation Multi-FX
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { "chorusTremoloMode", 1 }, "Modulation Mode",
            juce::StringArray { "Chorus", "Tremolo", "Flanger", "Ensemble", "Phaser", "Wow & Flutter", "Tape Delay" }, 0));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "chorusRate", 1 }, "Mod Rate / Time",
            juce::NormalisableRange<float>(0.05f, 12.0f, 0.05f), 1.2f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "chorusDepth", 1 }, "Mod Depth / Feedback",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.3f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "chorusMix", 1 }, "Mod Mix",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.2f));

        // Reverb FX
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { "reverbType", 1 }, "Reverb Type",
            juce::StringArray { "Plate", "Room", "Hall", "Spring" }, 0));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "reverbSize", 1 }, "Reverb Size",
            juce::NormalisableRange<float>(0.05f, 0.98f, 0.01f), 0.65f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "reverbDamp", 1 }, "Reverb Damping",
            juce::NormalisableRange<float>(0.05f, 0.95f, 0.01f), 0.35f));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "reverbMix", 1 }, "Reverb Mix",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.2f));

        // Global & Performance
        params.push_back(std::make_unique<juce::AudioParameterInt>(
            juce::ParameterID { "polyphony", 1 }, "Polyphony",
            1, 16, 16));

        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "masterGain", 1 }, "Master Volume",
            juce::NormalisableRange<float>(0.0f, 1.5f, 0.01f), 0.85f));

        // Playing. New parameters go at the end so that automation in old projects keeps its place.
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "rollRate", 2 }, "Roll Rate",
            juce::NormalisableRange<float>(0.0f, 24.0f, 0.1f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel("Hz").withStringFromValueFunction([](float v, int) { return v < 0.05f ? juce::String("Off") : juce::String(v, 1) + " Hz"; })));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "strumTime", 2 }, "Strum",
            juce::NormalisableRange<float>(0.0f, 150.0f, 1.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel("ms").withStringFromValueFunction([](float v, int) { return v < 0.5f ? juce::String("Off") : juce::String(juce::roundToInt(v)) + " ms"; })));
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { "inputMode", 2 }, "Audio Input",
            juce::StringArray { "Off", "With the Exciter", "Instead of the Exciter" }, 0));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "inputLevel", 2 }, "Audio Input Level",
            juce::NormalisableRange<float>(0.0f, 2.0f, 0.01f), 1.0f));
        params.push_back(std::make_unique<juce::AudioParameterBool>(juce::ParameterID { "mpe", 2 }, "MPE", false));
        params.push_back(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { "mpeBend", 2 }, "MPE Bend Range", 1, 96, 48));
        params.push_back(std::make_unique<juce::AudioParameterInt>(juce::ParameterID { "bendRange", 2 }, "Bend Range", 1, 24, 2));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "aftertouch", 2 }, "Aftertouch",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.0f));

        // A second shape, and something fixed to the string
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { "morphTo", 2 }, "Morph To",
            juce::StringArray { "String", "Clamped Tine", "Free Bar", "Membrane", "Plate", "Clamped Reed", "Steel Pan" }, 4));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "morph", 2 }, "Morph",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { "prepObject", 2 }, "Prepared With",
            juce::StringArray { "Nothing", "Rubber", "Bolt", "Screw", "Paper" }, 0));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "prepAmount", 2 }, "Object Size",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.5f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "prepPos", 2 }, "Object Position",
            juce::NormalisableRange<float>(0.02f, 0.5f, 0.01f), 0.14f));

        // More to the modulation effects
        params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { "delaySync", 3 }, "Delay Sync", getSyncNames(), 0));
        params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { "modShape", 3 }, "Mod Shape", getShapeNames(), 0));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "modChance", 3 }, "Mod Randomness", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.0f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "flutterDepth", 3 }, "Flutter", juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f), 0.3f));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID { "flutterRate", 3 }, "Flutter Rate", juce::NormalisableRange<float>(1.0f, 60.0f, 0.1f, 0.5f), 10.3f));

        return { params.begin(), params.end() };
    }

    PluginProcessor::PluginProcessor()
        : AudioProcessor(BusesProperties()
              .withInput("Exciter Input", juce::AudioChannelSet::stereo(), false)
              .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
          apvts(*this, &undoManager, "Parameters", createParameterLayout()),
          presetManager(apvts, undoManager),
          midiLearnManager(apvts)
    {
        midiLearnManager.onChange = [this] { projectChanged(); };
        #define MODELKEYS_CACHE(id) raw.id = apvts.getRawParameterValue(#id); jassert(raw.id != nullptr);
        MODELKEYS_RAW_PARAMS(MODELKEYS_CACHE)
        #undef MODELKEYS_CACHE

        presetManager.initialize();
    }

    const juce::Identifier PluginProcessor::bodyRecordingId { PresetManager::bodyRecordingProperty };
    const juce::Identifier PluginProcessor::bodyRecordingNameId { PresetManager::bodyRecordingNameProperty };

    void PluginProcessor::setBodyRecording(const juce::String& data, const juce::String& name)
    {
        undoManager.beginNewTransaction("Body recording");
        presetManager.setBodyRecording(data, name);
        projectChanged();
    }

    void PluginProcessor::BodyRecordingLoader::load()
    {
        followKnobs();
        auto& recording = owner.voiceManager.getBodyRecording();
        recording.setData(owner.apvts.state.getProperty(bodyRecordingId).toString());
        if (recording.isActive())
            startTimerHz(15);
        else
            stopTimer();
    }

    void PluginProcessor::BodyRecordingLoader::followKnobs()
    {
        if (owner.raw.bodySize != nullptr && owner.raw.bodyResonance != nullptr)
            owner.voiceManager.getBodyRecording().setShape(*owner.raw.bodySize, *owner.raw.bodyResonance);
    }

    PluginProcessor::~PluginProcessor()
    {
    }

    const juce::String PluginProcessor::getName() const
    {
        return "TopModel";
    }

    bool PluginProcessor::acceptsMidi() const { return true; }
    bool PluginProcessor::producesMidi() const { return false; }
    bool PluginProcessor::isMidiEffect() const { return false; }
    double PluginProcessor::getTailLengthSeconds() const
    {
        // Longest ring-out: a held-pedal note at full decay plus the reverb
        return static_cast<double>(raw.decayTime->load()) + 6.0;
    }

    int PluginProcessor::getNumPrograms()
    {
        return static_cast<int>(presetManager.getAllPresets().size());
    }

    int PluginProcessor::getCurrentProgram()
    {
        return presetManager.getCurrentPresetIndex();
    }

    void PluginProcessor::setCurrentProgram(int index)
    {
        presetManager.selectPreset(index);
    }

    const juce::String PluginProcessor::getProgramName(int index)
    {
        const auto& list = presetManager.getAllPresets();
        if (index >= 0 && index < static_cast<int>(list.size()))
            return list[index].name;
        return {};
    }

    void PluginProcessor::changeProgramName(int index, const juce::String& newName)
    {
        juce::ignoreUnused(index, newName);
    }

    void PluginProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
    {
        bodyRecordingLoader.followKnobs();
        voiceManager.prepare(sampleRate, samplesPerBlock);
        inputMono.assign(static_cast<size_t>(std::max(1, samplesPerBlock)), 0.0f);
        mpe.reset();
    }

    void PluginProcessor::releaseResources()
    {
        voiceManager.reset();
    }

    bool PluginProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
    {
        // Stereo output only
        if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
            return false;
        const auto in = layouts.getMainInputChannelSet();
        return in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    }

    void PluginProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
    {
        juce::ScopedNoDenormals noDenormals;

        const int numSamples = buffer.getNumSamples();
        if (numSamples == 0) return;

        // The audio input shares the output's buffer, so keep a mono copy before clearing it.
        // A host may send more samples than it announced; those get no input.
        const int inputMode = static_cast<int>(*raw.inputMode);
        const bool useInput = inputMode > 0 && hasAudioInput() && numSamples <= static_cast<int>(inputMono.size());
        if (useInput)
        {
            const auto in = getBusBuffer(buffer, true, 0);
            juce::FloatVectorOperations::copy(inputMono.data(), in.getReadPointer(0), numSamples);
            if (in.getNumChannels() > 1)
            {
                juce::FloatVectorOperations::add(inputMono.data(), in.getReadPointer(1), numSamples);
                juce::FloatVectorOperations::multiply(inputMono.data(), 0.5f, numSamples);
            }
        }

        // Clear output buffer
        buffer.clear();

        // 1. Process keyboard state for GUI on-screen keyboard
        keyboardState.processNextMidiBuffer(midiMessages, 0, numSamples, true);

        // 2. Read parameters from APVTS
        const auto excType = static_cast<ExciterType>(static_cast<int>(*raw.exciterType));
        const float hardness = *raw.hardness;
        const float contactPos = *raw.contactPos;
        const float stiffness = *raw.stiffness;
        const float bowSpeed = *raw.bowSpeed;
        const float bowForce = *raw.bowForce;
        const float strikeClick = *raw.strikeClick;
        const float rosinGrit = *raw.rosinGrit;
        const float particleDensity = *raw.particleDensity;
        const float particleScatter = *raw.particleScatter;

        const auto resType = static_cast<ResonatorType>(static_cast<int>(*raw.resonatorType));
        const float decayTime = *raw.decayTime;
        const float brightness = *raw.brightness;
        const float inharmonicity = *raw.inharmonicity;
        const float damperRelease = *raw.damperRelease;
        const float pitchDropAmount = *raw.pitchDropAmount;
        const float pitchDropDecay = *raw.pitchDropDecay;
        const float beatingBloom = *raw.beatingBloom;
        const float materialBalance = *raw.materialBalance;

        const auto bodyType = static_cast<BodyType>(static_cast<int>(*raw.bodyType));
        const float bodySize = *raw.bodySize;
        const float bodyResonance = *raw.bodyResonance;
        const float bodyMix = *raw.bodyMix;

        const auto pkType = static_cast<PickupType>(static_cast<int>(*raw.pickupType));
        const float pickupPos = *raw.pickupPos;
        const float pickupDrive = *raw.pickupDrive;
        const float pickupTone = *raw.pickupTone;

        const auto preMode = static_cast<PreampType>(static_cast<int>(*raw.preampMode));
        const float preampDrive = *raw.preampDrive;
        const float preampTone = *raw.preampTone;
        const float preampLevel = *raw.preampLevel;

        const auto modMode = static_cast<ChorusTremolo::Mode>(static_cast<int>(*raw.chorusTremoloMode));
        const float modRate = *raw.chorusRate;
        const float modDepth = *raw.chorusDepth;
        const float modMix = *raw.chorusMix;

        if (const auto* head = getPlayHead())
            if (const auto position = head->getPosition())
                if (const auto bpm = position->getBpm(); bpm && *bpm > 0.0)
                    tempo.store(*bpm, std::memory_order_relaxed);
        ChorusTremolo::Motion motion;
        motion.shape = static_cast<ModulationShape>(static_cast<int>(*raw.modShape));
        motion.chance = *raw.modChance;
        motion.flutterDepth = *raw.flutterDepth;
        motion.flutterRate = *raw.flutterRate;
        motion.delaySeconds = syncedDelay(static_cast<int>(*raw.delaySync), tempo.load(std::memory_order_relaxed));

        const auto revType = static_cast<PlateReverb::Type>(static_cast<int>(*raw.reverbType));
        const float revSize = *raw.reverbSize;
        const float revDamp = *raw.reverbDamp;
        const float revMix = *raw.reverbMix;

        const int polyphony = static_cast<int>(*raw.polyphony);
        const float masterGain = *raw.masterGain;

        NoteSettings settings { excType, hardness, contactPos, stiffness, bowSpeed, bowForce,
                                strikeClick, rosinGrit, particleDensity, particleScatter,
                                resType, decayTime, brightness, inharmonicity, pickupPos,
                                pitchDropAmount, pitchDropDecay, beatingBloom, materialBalance,
                                pkType, pickupDrive, pickupTone };
        settings.silentStrike = inputMode == 2;
        settings.extras = { static_cast<ResonatorType>(static_cast<int>(*raw.morphTo)), *raw.morph,
                            static_cast<ResonatorModel::Preparation>(static_cast<int>(*raw.prepObject)), *raw.prepAmount, *raw.prepPos };
        voiceManager.setMorph(*raw.morph);
        mpe.configure(*raw.mpe > 0.5f, *raw.mpeBend, *raw.bendRange);
        tuning.update();

        // 3. Configure voice manager subsystems
        voiceManager.setPolyphony(polyphony);
        voiceManager.configurePlaying(*raw.rollRate >= 0.05f ? raw.rollRate->load() : 0.0f, *raw.strumTime * 0.001f);
        voiceManager.configureBody(bodyType, bodySize, bodyResonance, bodyMix);
        voiceManager.configurePreamp(preMode, preampDrive, preampTone, preampLevel);
        voiceManager.configureChorusTremolo(modMode, modRate, modDepth, modMix, motion);
        voiceManager.configureReverb(revType, revSize, revDamp, revMix);

        // 4. Handle incoming MIDI events, rendering up to each one so timing is sample-accurate
        float* leftChannel = buffer.getWritePointer(0);
        float* rightChannel = buffer.getWritePointer(1);
        int rendered = 0;

        for (const auto metadata : midiMessages)
        {
            const auto msg = metadata.getMessage();

            const int eventPos = juce::jlimit(rendered, numSamples, metadata.samplePosition);
            if (eventPos > rendered)
            {
                voiceManager.setInput(useInput ? inputMono.data() + rendered : nullptr, *raw.inputLevel);
                voiceManager.processBlock(leftChannel + rendered, rightChannel + rendered, eventPos - rendered, masterGain);
                rendered = eventPos;
            }

            if (mpe.handle(msg))
            {
                const auto& e = mpe.get(msg.getChannel());
                voiceManager.setNoteExpression(msg.getChannel(), e.bendSemitones, e.pressure);
                continue;
            }

            // Check MIDI learn dispatcher first
            if (midiLearnManager.handleMidiMessage(msg))
            {
                continue;
            }

            if (msg.isNoteOn() && msg.getVelocity() > 0)
            {
                if (!tuning.isNoteUsed(msg.getNoteNumber()))
                    continue; // the keyboard map leaves this key silent
                NotePlay play;
                if (tuning.isActive())
                    play.frequency = static_cast<float>(tuning.getFrequency(static_cast<float>(msg.getNoteNumber())));
                if ((play.channel = mpe.noteChannel(msg)) > 1)
                {
                    const auto& e = mpe.get(play.channel);
                    play.noteBend = e.bendSemitones;
                    play.pressure = e.pressure;
                    play.slide = e.slide;
                }
                voiceManager.noteOn(msg.getNoteNumber(), msg.getFloatVelocity(), settings, play);
            }
            else if (msg.isNoteOff() || (msg.isNoteOn() && msg.getVelocity() == 0))
            {
                voiceManager.noteOff(msg.getNoteNumber(), msg.isNoteOff() ? msg.getFloatVelocity() : 0.5f, damperRelease, mpe.noteChannel(msg));
            }
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            {
                voiceManager.allNotesOff(damperRelease);
            }
            else if (msg.isController())
            {
                if (msg.getControllerNumber() == 64)
                {
                    // MIDI CC 64: Damper / Sustain Pedal
                    voiceManager.setSustainPedal(static_cast<float>(msg.getControllerValue()) / 127.0f, damperRelease);
                    voiceManager.configureBody(bodyType, bodySize, bodyResonance, bodyMix);
                }
                else if (msg.getControllerNumber() == 66)
                    voiceManager.setSostenutoPedal(msg.getControllerValue() >= 64, damperRelease);
                else if (msg.getControllerNumber() == 67)
                    voiceManager.setSoftPedal(msg.getControllerValue() >= 64);
                else if (msg.getControllerNumber() == 1)
                {
                    // MIDI CC 1: Mod Wheel (Expressive singing vibrato)
                    const float modWheel = static_cast<float>(msg.getControllerValue()) / 127.0f;
                    voiceManager.setModWheel(modWheel);
                }
            }
            else if (msg.isPitchWheel())
            {
                const float bendNorm = static_cast<float>(msg.getPitchWheelValue() - 8192) / 8192.0f;
                voiceManager.setPitchBend(bendNorm * mpe.getMasterBendRange());
            }
            else if (msg.isChannelPressure())
                voiceManager.setPressure(-1, *raw.aftertouch * static_cast<float>(msg.getChannelPressureValue()) / 127.0f);
            else if (msg.isAftertouch())
                voiceManager.setPressure(msg.getNoteNumber(), *raw.aftertouch * static_cast<float>(msg.getAfterTouchValue()) / 127.0f);
        }

        // 5. Render the rest of the block
        voiceManager.setInput(useInput ? inputMono.data() + rendered : nullptr, *raw.inputLevel);
        if (rendered < numSamples)
            voiceManager.processBlock(leftChannel + rendered, rightChannel + rendered, numSamples - rendered, masterGain);

        // 6. Update peak meters for GUI
        float peakL = buffer.getMagnitude(0, 0, numSamples);
        float peakR = buffer.getMagnitude(1, 0, numSamples);
        meterL.store(peakL);
        meterR.store(peakR);
    }

    bool PluginProcessor::hasEditor() const { return true; }

    juce::AudioProcessorEditor* PluginProcessor::createEditor()
    {
        return new PluginEditor(*this);
    }

    void PluginProcessor::getStateInformation(juce::MemoryBlock& destData)
    {
        auto stateTree = apvts.copyState();
        std::unique_ptr<juce::XmlElement> xml(stateTree.createXml());
        xml->setAttribute("editorWidth", editorWidth);
        xml->setAttribute("editorHeight", editorHeight);
        xml->createNewChildElement("Tuning")->setAttribute("data", tuning.toText());
        xml->addChildElement(midiLearnManager.createXml().release());
        copyXmlToBinary(*xml, destData);
    }

    void PluginProcessor::setStateInformation(const void* data, int sizeInBytes)
    {
        std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));
        if (xmlState != nullptr && xmlState->hasTagName(apvts.state.getType()))
        {
            // Projects from before these were saved keep the current tuning's default and this computer's MIDI map
            const auto* savedTuning = xmlState->getChildByName("Tuning");
            tuning.fromText(savedTuning != nullptr ? savedTuning->getStringAttribute("data") : juce::String());
            if (const auto* map = xmlState->getChildByName(MidiLearnManager::xmlTag))
                midiLearnManager.loadFromProject(*map);
            editorWidth = xmlState->getIntAttribute("editorWidth", editorWidth);
            editorHeight = xmlState->getIntAttribute("editorHeight", editorHeight);
            xmlState->removeAttribute("editorWidth");
            xmlState->removeAttribute("editorHeight");
            xmlState->deleteAllChildElementsWithTagName("Tuning");
            xmlState->deleteAllChildElementsWithTagName(MidiLearnManager::xmlTag);
            auto restored = juce::ValueTree::fromXml(*xmlState);
            // Wow and flutter used to share their controls
            const auto saved = [&restored](const char* id) { return restored.getChildWithProperty("id", id); };
            if (!saved("flutterDepth").isValid())
            {
                const float depth = saved("chorusDepth").getProperty("value", 0.3f), rate = saved("chorusRate").getProperty("value", 1.2f);
                restored.appendChild(juce::ValueTree("PARAM", { { "id", "flutterDepth" }, { "value", depth } }), nullptr);
                restored.appendChild(juce::ValueTree("PARAM", { { "id", "flutterRate" }, { "value", PresetManager::oldFlutterRate(rate) } }), nullptr);
            }
            // Controls newer than the project start at their defaults, not where they happen to be now
            for (auto* p : getParameters())
                if (auto* param = dynamic_cast<juce::RangedAudioParameter*>(p))
                    if (!restored.getChildWithProperty("id", param->paramID).isValid())
                        restored.appendChild(juce::ValueTree("PARAM", { { "id", param->paramID }, { "value", param->convertFrom0to1(param->getDefaultValue()) } }), nullptr);
            apvts.replaceState(restored);
            abCompare.projectLoaded();
            presetManager.projectLoaded();
        }
    }
}

// JUCE Plugin Entry Point
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ModelKeys::PluginProcessor();
}
