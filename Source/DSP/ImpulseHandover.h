#pragma once

#include <juce_dsp/juce_dsp.h>
#include <atomic>

namespace ModelKeys
{
/** Gives a new impulse response to a convolution that is playing.

    juce::dsp::Convolution can only be loaded by the thread that calls its process(): loading from another one meanwhile
    ends in a crash. So the other thread leaves the response here, and the audio thread loads it before its next block. */
class ImpulseHandover
{
public:
    using Convolution = juce::dsp::Convolution;

    /** Any thread but the audio thread. A response that was left before and not taken yet is dropped */
    void offer(juce::AudioBuffer<float>&& audio, double sampleRate, Convolution::Stereo stereo, Convolution::Trim trim, Convolution::Normalise normalise, int id = 0)
    {
        Impulse incoming { std::move(audio), sampleRate, stereo, trim, normalise, id };
        const juce::SpinLock::ScopedLockType sl(lock);
        std::swap(waiting, incoming); // the old one is freed after the lock is
        ready.store(true, std::memory_order_release);
    }

    /** Audio thread, or any other while nothing plays. Returns the id of the response that was loaded, or -1 */
    int loadInto(Convolution& convolution) noexcept
    {
        if (!ready.load(std::memory_order_acquire))
            return -1;
        const juce::SpinLock::ScopedTryLockType sl(lock);
        if (!sl.isLocked())
            return -1; // being replaced right now: next block
        ready.store(false, std::memory_order_relaxed);
        convolution.loadImpulseResponse(std::move(waiting.audio), waiting.sampleRate, waiting.stereo, waiting.trim, waiting.normalise);
        return waiting.id;
    }

    /** While nothing plays */
    void clear()
    {
        const juce::SpinLock::ScopedLockType sl(lock);
        ready.store(false, std::memory_order_relaxed);
    }

private:
    struct Impulse
    {
        juce::AudioBuffer<float> audio;
        double sampleRate = 48000.0;
        Convolution::Stereo stereo = Convolution::Stereo::yes;
        Convolution::Trim trim = Convolution::Trim::no;
        Convolution::Normalise normalise = Convolution::Normalise::no;
        int id = 0;
    };
    juce::SpinLock lock;
    Impulse waiting;
    std::atomic<bool> ready { false };
};
}
