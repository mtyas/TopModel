#pragma once

#include "ImpulseHandover.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <cmath>
#include <vector>

namespace ModelKeys
{
    /** The instrument body as a recording (an impulse response) instead of the modelled one.
        Size makes it longer and lower, Resonance sets how long it rings, Mix is how much of it is heard.

        The recording travels as text inside projects and presets, so there is no file to lose. */
    class BodyRecording
    {
    public:
        static constexpr double maxSeconds = 2.0;

        /** Reads an audio file. Returns the text to store, or an empty string and the reason */
        static juce::String fromFile(const juce::File& file, juce::String& error)
        {
            juce::AudioFormatManager formats;
            formats.registerBasicFormats();
            const std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
            if (reader == nullptr || reader->sampleRate < 1000.0 || reader->numChannels < 1)
            {
                error = file.getFileName() + " can't be read.";
                return {};
            }
            // What comes before the hit would only delay the sound
            juce::AudioBuffer<float> audio(juce::jmin(2, static_cast<int>(reader->numChannels)),
                                           static_cast<int>(juce::jmin(reader->lengthInSamples, static_cast<juce::int64>(reader->sampleRate * 10.0))));
            reader->read(&audio, 0, audio.getNumSamples(), 0, true, true);
            const float peak = audio.getMagnitude(0, audio.getNumSamples());
            if (!(peak > 1.0e-6f) || !std::isfinite(peak))
            {
                error = file.getFileName() + " is silent.";
                return {};
            }
            int start = 0;
            while (audio.getMagnitude(start, 1) < peak * 0.05f)
                ++start;
            start = juce::jmax(0, start - static_cast<int>(reader->sampleRate * 0.0005));
            const int length = juce::jmin(audio.getNumSamples() - start, static_cast<int>(reader->sampleRate * maxSeconds));

            juce::AudioBuffer<float> kept(audio.getNumChannels(), length);
            for (int c = 0; c < kept.getNumChannels(); ++c)
                kept.copyFrom(c, 0, audio, c, start, length);
            kept.applyGain(0.9f / peak);
            kept.applyGainRamp(juce::jmax(0, length - length / 10), length - juce::jmax(0, length - length / 10), 1.0f, 0.0f);
            return encode(kept, reader->sampleRate);
        }

        static juce::String encode(const juce::AudioBuffer<float>& audio, double sampleRate)
        {
            juce::MemoryBlock data;
            {
                auto stream = std::make_unique<juce::MemoryOutputStream>(data, false);
                juce::FlacAudioFormat flac;
                std::unique_ptr<juce::AudioFormatWriter> writer(flac.createWriterFor(stream.get(), sampleRate, static_cast<unsigned int>(audio.getNumChannels()), 24, {}, 5));
                if (writer == nullptr)
                    return {};
                stream.release();
                writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples());
            }
            return juce::Base64::toBase64(data.getData(), data.getSize());
        }

        /** Empty text: no recording, the modelled body is heard. Any thread but the audio thread */
        void setData(const juce::String& text)
        {
            const juce::ScopedLock sl(lock);
            if (text == current)
                return;
            current = text;
            source.setSize(0, 0);
            juce::MemoryOutputStream decoded;
            if (text.isNotEmpty() && juce::Base64::convertFromBase64(decoded, text))
            {
                juce::FlacAudioFormat flac;
                const std::unique_ptr<juce::AudioFormatReader> reader(flac.createReaderFor(new juce::MemoryInputStream(decoded.getMemoryBlock(), true), true));
                if (reader != nullptr && reader->sampleRate >= 1000.0 && reader->lengthInSamples > 0 && reader->numChannels > 0)
                {
                    const int length = static_cast<int>(juce::jmin(reader->lengthInSamples, static_cast<juce::int64>(reader->sampleRate * maxSeconds) + 1));
                    source.setSize(juce::jmin(2, static_cast<int>(reader->numChannels)), length);
                    reader->read(&source, 0, length, 0, true, true);
                    sourceRate = reader->sampleRate;
                }
            }
            rebuild();
            active = source.getNumSamples() > 0;
        }

        /** Follows the knobs. Any thread but the audio thread; cheap when nothing changed */
        void setShape(float newSize, float newResonance)
        {
            const juce::ScopedLock sl(lock);
            if (std::abs(newSize - size) < 0.001f && std::abs(newResonance - resonance) < 0.001f)
                return;
            size = newSize;
            resonance = newResonance;
            rebuild();
        }

        bool isActive() const noexcept { return active.load(std::memory_order_relaxed); }

        void prepare(double sampleRate, int maxBlock)
        {
            const juce::ScopedLock sl(lock);
            fs = sampleRate;
            wet.setSize(2, juce::jmax(1, maxBlock));
            rebuild();
            handover.loadInto(convolution); // what is loaded before prepare() is ready when it returns
            convolution.prepare({ sampleRate, static_cast<juce::uint32>(juce::jmax(1, maxBlock)), 2 });
            amount = isActive() ? 1.0f : 0.0f;
            heard = 0.0f;
        }

        void reset()
        {
            convolution.reset();
            amount = isActive() ? 1.0f : 0.0f;
        }

        /** Audio thread. How much of the recording is in use now: 0 = none, so the modelled body can do its work */
        float getAmount() const noexcept { return amount; }

        /** Replaces the modelled body in `left` and `right` (which hold its output) with the recording.
            `dryL` and `dryR` hold what goes into the body. At most the prepared block size. */
        void process(const float* dryL, const float* dryR, float* left, float* right, int numSamples, float mix) noexcept
        {
            handover.loadInto(convolution);
            const float target = isActive() ? 1.0f : 0.0f;
            if (target == 0.0f && amount == 0.0f)
                return;
            if (amount == 0.0f)
                convolution.reset(); // what rang when it was last in use
            wet.copyFrom(0, 0, dryL, numSamples);
            wet.copyFrom(1, 0, dryR, numSamples);
            juce::dsp::AudioBlock<float> block(wet.getArrayOfWritePointers(), 2, static_cast<size_t>(numSamples));
            convolution.process(juce::dsp::ProcessContextReplacing<float>(block));

            const float step = static_cast<float>(1.0 / (0.02 * fs));
            const float mixStep = (mix - heard) / static_cast<float>(numSamples);
            const float* wetL = wet.getReadPointer(0);
            const float* wetR = wet.getReadPointer(1);
            for (int i = 0; i < numSamples; ++i)
            {
                amount = target > amount ? juce::jmin(target, amount + step) : juce::jmax(target, amount - step);
                heard += mixStep;
                left[i]  += amount * ((1.0f - heard) * dryL[i] + heard * wetL[i] - left[i]);
                right[i] += amount * ((1.0f - heard) * dryR[i] + heard * wetR[i] - right[i]);
            }
        }

        int getMaxBlock() const noexcept { return wet.getNumSamples(); }

    private:
        // The recording at the plugin's sample rate, stretched and damped
        void rebuild()
        {
            if (source.getNumSamples() == 0 || fs <= 0.0)
                return;
            const double ratio = sourceRate / (fs * size); // source samples per output sample
            juce::AudioBuffer<float> shaped(2, juce::jmax(16, static_cast<int>(source.getNumSamples() / ratio)));
            {
                auto copy = source;
                juce::MemoryAudioSource memory(copy, false);
                juce::ResamplingAudioSource resampler(&memory, false, copy.getNumChannels());
                resampler.setResamplingRatio(ratio);
                resampler.prepareToPlay(shaped.getNumSamples(), fs);
                shaped.clear();
                juce::AudioBuffer<float> target(shaped.getArrayOfWritePointers(), copy.getNumChannels(), shaped.getNumSamples());
                resampler.getNextAudioBlock(juce::AudioSourceChannelInfo(target));
                if (copy.getNumChannels() == 1)
                    shaped.copyFrom(1, 0, shaped, 0, 0, shaped.getNumSamples());
            }
            // Resonance 1 leaves it as it was recorded; less makes it die away sooner
            const double ring = 0.06 * resonance / (1.001 - resonance); // seconds until 60 dB lower
            const float fall = static_cast<float>(std::exp(-6.9078 / (ring * fs)));
            float energy = 1.0e-9f;
            for (int c = 0; c < 2; ++c)
            {
                float level = 1.0f, sum = 0.0f;
                auto* d = shaped.getWritePointer(c);
                for (int i = 0; i < shaped.getNumSamples(); ++i, level *= fall)
                {
                    d[i] *= level;
                    sum += d[i] * d[i];
                }
                energy = juce::jmax(energy, sum);
            }
            shaped.applyGain(1.0f / std::sqrt(energy)); // as loud as the string without a body
            handover.offer(std::move(shaped), fs, juce::dsp::Convolution::Stereo::yes, juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
        }

        juce::CriticalSection lock; // never taken by the audio thread
        juce::String current;
        juce::AudioBuffer<float> source;
        double sourceRate = 48000.0, fs = 0.0;
        float size = 1.0f, resonance = 1.0f;

        juce::dsp::Convolution convolution;
        ImpulseHandover handover;
        juce::AudioBuffer<float> wet;
        std::atomic<bool> active { false };
        float amount = 0.0f, heard = 0.0f;
    };
}
