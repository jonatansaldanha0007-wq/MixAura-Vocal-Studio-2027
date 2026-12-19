#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <memory>
#include <vector>

namespace mixaura
{
/** Preloaded one-shot sample player for the optional preset roar.
    File decoding and allocation happen only during construction/setup. process()
    is allocation-free and adds the sample after the vocal limiter. */
class RoarPlayer
{
public:
    struct Sound
    {
        std::vector<float> left, right;
        double sampleRate = 44100.0;
    };

    void loadEmbedded (int, const void* data, int dataSize)
    {
        if (data == nullptr || dataSize <= 0) return;
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        auto stream = std::make_unique<juce::MemoryInputStream> (data, (size_t) dataSize, false);
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (std::move (stream)));
        if (! reader) return;
        Sound sound;
        if (decode (*reader, sound)) embedded.push_back (std::move (sound));
    }

    void loadFrom (const juce::File& folder)
    {
        userSounds.clear();
        if (! folder.isDirectory()) return;
        juce::Array<juce::File> files;
        folder.findChildFiles (files, juce::File::findFiles, false, "*.wav;*.aif;*.aiff;*.flac;*.ogg");
        files.sort();
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        for (const auto& file : files)
        {
            std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
            if (! reader) continue;
            Sound sound;
            if (decode (*reader, sound)) userSounds.push_back (std::move (sound));
        }
    }

    static juce::File defaultFolder()
    {
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
            .getChildFile ("MixAura").getChildFile ("Roars");
    }

    int numEmbedded() const noexcept { return (int) embedded.size(); }
    int numLoaded() const noexcept { return (int) (embedded.size() + userSounds.size()); }

    bool hasSoundFor (int preset) const noexcept
    {
        juce::ignoreUnused (preset);
        return ! userSounds.empty() || ! embedded.empty();
    }

    void prepare (double newSampleRate) noexcept
    {
        outputSampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
        playing = false;
        previousPlaying = false;
        position = previousPosition = 0.0;
        fade = previousFade = 0.0f;
        fadeStep = (float) (1.0 / std::max (1.0, outputSampleRate * 0.010));
    }

    void trigger (int preset) noexcept
    {
        const auto& pool = userSounds.empty() ? embedded : userSounds;
        if (pool.empty()) return;

        if (playing)
        {
            previousSound = activeSound;
            previousPosition = position;
            previousFade = fade;
            previousPlaying = true;
        }
        else
            previousPlaying = false;

        const int index = std::abs (preset) % (int) pool.size();
        activeSound = &pool[(size_t) index];
        position = 0.0;
        fade = 0.0f;
        playing = true;
        starts.fetch_add (1, std::memory_order_relaxed);
    }

    void process (float* const* channels, int numChannels, int numSamples, bool enabled, float gain) noexcept
    {
        if (! enabled || channels == nullptr || numChannels <= 0)
        {
            playing = false;
            previousPlaying = false;
            return;
        }

        const float g = std::isfinite (gain) ? std::max (0.0f, gain) : 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            float l = 0.0f, r = 0.0f;
            if (playing && activeSound != nullptr)
            {
                readSample (*activeSound, position, l, r);
                const float a = std::min (1.0f, fade);
                l *= a; r *= a;
                fade = std::min (1.0f, fade + fadeStep);
                if (position >= (double) activeSound->left.size()) playing = false;
                else position += activeSound->sampleRate / outputSampleRate;
            }

            if (previousPlaying && previousSound != nullptr)
            {
                float oldL = 0.0f, oldR = 0.0f;
                readSample (*previousSound, previousPosition, oldL, oldR);
                const float oldGain = previousFade * std::max (0.0f, 1.0f - fade);
                l += oldL * oldGain; r += oldR * oldGain;
                previousPosition += previousSound->sampleRate / outputSampleRate;
                previousFade = std::max (0.0f, previousFade - fadeStep);
                if (previousFade <= 0.0f || previousPosition >= (double) previousSound->left.size())
                    previousPlaying = false;
            }

            channels[0][i] += l * g;
            if (numChannels > 1) channels[1][i] += r * g;
        }
    }

    std::atomic<int> starts { 0 };

private:
    static bool decode (juce::AudioFormatReader& reader, Sound& sound)
    {
        if (reader.lengthInSamples <= 0 || reader.lengthInSamples > (int64) reader.sampleRate * 600)
            return false;
        const int samples = (int) reader.lengthInSamples;
        juce::AudioBuffer<float> buffer (2, samples);
        buffer.clear();
        if (! reader.read (&buffer, 0, samples, 0, true, true)) return false;
        sound.left.resize ((size_t) samples);
        sound.right.resize ((size_t) samples);
        sound.sampleRate = reader.sampleRate > 0.0 ? reader.sampleRate : 44100.0;
        for (int i = 0; i < samples; ++i)
        {
            sound.left[(size_t) i] = buffer.getSample (0, i);
            sound.right[(size_t) i] = reader.numChannels > 1 ? buffer.getSample (1, i) : sound.left[(size_t) i];
        }
        return true;
    }

    static void readSample (const Sound& sound, double pos, float& left, float& right) noexcept
    {
        const auto size = (int) sound.left.size();
        if (size <= 0 || pos < 0.0 || pos >= (double) size) return;
        const int i0 = (int) pos;
        const int i1 = std::min (size - 1, i0 + 1);
        const float frac = (float) (pos - (double) i0);
        left = sound.left[(size_t) i0] + frac * (sound.left[(size_t) i1] - sound.left[(size_t) i0]);
        right = sound.right[(size_t) i0] + frac * (sound.right[(size_t) i1] - sound.right[(size_t) i0]);
    }

    std::vector<Sound> embedded, userSounds;
    const Sound* activeSound = nullptr;
    const Sound* previousSound = nullptr;
    double outputSampleRate = 44100.0, position = 0.0, previousPosition = 0.0;
    float fade = 0.0f, previousFade = 0.0f, fadeStep = 0.002f;
    bool playing = false, previousPlaying = false;
};
} // namespace mixaura
