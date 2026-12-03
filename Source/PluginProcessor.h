#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <cstdint>

class BleepProcessor : public juce::AudioProcessor
{
public:
    // One step of the 16-step pattern. Packed into one int so the GUI and the
    // audio thread can share it without locks.
    struct Step
    {
        bool on = false, accent = false, slide = false;
        int note = 0;   // semitones above the base note

        int pack() const
        {
            return (on ? 1 : 0) | (accent ? 2 : 0) | (slide ? 4 : 0) | ((note + 64) << 8);
        }
        static Step unpack (int b)
        {
            Step s;
            s.on = (b & 1) != 0;
            s.accent = (b & 2) != 0;
            s.slide = (b & 4) != 0;
            s.note = (b >> 8) - 64;
            return s;
        }
    };

    BleepProcessor();

    void prepareToPlay (double sampleRate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Techno Bleeps"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- used by the editor
    Step getStep (int i) const { return Step::unpack (stepBits[(size_t) i].load()); }
    void setStep (int i, const Step& s) { stepBits[(size_t) i].store (s.pack()); }
    int  getCurrentStep() const { return currentStep.load(); }
    void clearPattern();
    int  quantizeToScale (int semitones) const;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;   // on-screen keyboard feeds this

private:
    float P (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    void generate (int seed);
    void ensurePattern (int bar);
    void trigger (const Step& s, float baseNote, double stepSamples, float gateLen, float accAmt);
    void noteOn (int note, int velocity, bool playMode);
    void noteOff (int note, bool playMode);
    int  currentTranspose (bool playMode) const;

    std::array<std::atomic<int>, 16> stepBits;
    std::atomic<int> currentStep { -1 };
    std::atomic<uint32_t> lastGenKey { 0 };
    std::atomic<bool> haveGen { false };

    // held MIDI notes (audio thread only)
    int held[16] {};
    int heldCount = 0;

    double sr = 44100.0, ppq = 0.0;
    long long lastIdx = -1;

    // voice
    float phase = 0, freq = 110, targetFreq = 110;
    float ampEnv = 0, smoothAmp = 0, fenv = 0, accBoost = 1;
    float ic1 = 0, ic2 = 0;
    bool gate = false, sliding = false;
    long long gateSamples = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BleepProcessor)
};
