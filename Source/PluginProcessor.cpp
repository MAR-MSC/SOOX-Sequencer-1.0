#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <limits>

namespace
{
    struct Scale { const char* name; std::vector<int> notes; };
    const std::vector<Scale>& scales()
    {
        static const std::vector<Scale> s {
            { "Minor",      { 0, 2, 3, 5, 7, 8, 10 } },
            { "Phrygian",   { 0, 1, 3, 5, 7, 8, 10 } },
            { "Harm Minor", { 0, 2, 3, 5, 7, 8, 11 } },
            { "Minor Pent", { 0, 3, 5, 7, 10 } },
            { "Whole Tone", { 0, 2, 4, 6, 8, 10 } },
            { "Chromatic",  { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } }
        };
        return s;
    }

    float polyBlep (float t, float dt)
    {
        if (t < dt)        { t /= dt;             return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }

    float midiToHz (int note) { return 440.0f * std::pow (2.0f, ((float) note - 69.0f) / 12.0f); }

    juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
    {
        using namespace juce;
        std::vector<std::unique_ptr<RangedAudioParameter>> p;

        auto choice = [&] (const char* id, const char* name, StringArray items, int def)
        { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };

        auto num = [&] (const char* id, const char* name, float lo, float hi, float def,
                        float centre = -1.0f, int decimals = 2, const String& unit = {})
        {
            NormalisableRange<float> r (lo, hi);
            if (centre > 0.0f) r.setSkewForCentre (centre);
            auto attrs = AudioParameterFloatAttributes().withStringFromValueFunction (
                [decimals, unit] (float v, int) { return String (v, decimals) + unit; });
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, attrs));
        };

        auto integer = [&] (const char* id, const char* name, int lo, int hi, int def)
        { p.push_back (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, lo, hi, def)); };

        StringArray scaleNames;
        for (auto& s : scales()) scaleNames.add (s.name);

        choice ("pattern", "Pattern", { "Random", "Acid", "Pulse", "Arp", "Euclid", "Offbeat" }, 1);
        integer ("seed", "Seed", 0, 999, 1);
        choice ("mutate", "Mutate", { "Never", "1 bar", "2 bars", "4 bars", "8 bars" }, 0);
        num ("density", "Density", 0.0f, 1.0f, 0.6f);
        integer ("length", "Length", 4, 16, 16);
        choice ("rate", "Rate", { "1/8", "1/16", "1/16T", "1/32" }, 1);
        choice ("sync", "Clock", { "Free", "Host" }, 0);
        num ("tempo", "Tempo", 60.0f, 200.0f, 135.0f, -1.0f, 1, " BPM");
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "run", 1 }, "Play", true));

        choice ("root", "Root", { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0);
        choice ("scale", "Scale", scaleNames, 0);
        integer ("octave", "Octave", 1, 5, 3);
        integer ("range", "Range", 1, 3, 2);

        choice ("wave", "Wave", { "Saw", "Square", "Triangle" }, 0);
        num ("cutoff", "Cutoff", 80.0f, 8000.0f, 700.0f, 600.0f, 0, " Hz");
        num ("res", "Resonance", 0.0f, 1.0f, 0.65f);
        num ("envmod", "Env mod", 0.0f, 1.0f, 0.6f);
        num ("fdecay", "Filter decay", 30.0f, 800.0f, 160.0f, 200.0f, 0, " ms");
        num ("decay", "Amp decay", 40.0f, 800.0f, 180.0f, 200.0f, 0, " ms");
        num ("gate", "Gate", 0.05f, 1.0f, 0.45f);
        num ("glide", "Slide", 10.0f, 200.0f, 60.0f, -1.0f, 0, " ms");
        num ("accent", "Accent", 0.0f, 1.0f, 0.6f);
        num ("drive", "Drive", 0.0f, 1.0f, 0.3f);
        num ("volume", "Volume", -30.0f, 6.0f, -6.0f, -1.0f, 1, " dB");

        choice ("keys", "Keys", { "Play", "Transpose" }, 0);

        return { p.begin(), p.end() };
    }
}

BleepProcessor::BleepProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", makeLayout())
{
    for (auto& b : stepBits) b.store (Step{}.pack());
}

juce::AudioProcessorEditor* BleepProcessor::createEditor()
{
    return new BleepEditor (*this);
}

void BleepProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    ppq = 0.0; lastIdx = -1;
    gate = false; ampEnv = smoothAmp = fenv = 0; ic1 = ic2 = 0;
    heldCount = 0;
}

void BleepProcessor::clearPattern()
{
    for (int i = 0; i < 16; ++i)
    {
        auto s = getStep (i);
        s.on = s.accent = s.slide = false;
        setStep (i, s);
    }
}

int BleepProcessor::quantizeToScale (int semis) const
{
    const auto& sc = scales()[(size_t) juce::jlimit (0, (int) scales().size() - 1, (int) P ("scale"))].notes;
    int best = 0, bestDist = 1000;
    for (int oct = 0; oct <= 3; ++oct)
        for (int n : sc)
        {
            const int c = oct * 12 + n;
            const int d = std::abs (c - semis);
            if (d < bestDist) { bestDist = d; best = c; }
        }
    return best;
}

void BleepProcessor::generate (int seed)
{
    juce::Random rnd (seed * 7919 + 17);
    const int pat = (int) P ("pattern");
    const float density = P ("density");
    const auto& sc = scales()[(size_t) juce::jlimit (0, (int) scales().size() - 1, (int) P ("scale"))].notes;
    const int sl = (int) sc.size();
    const int range = (int) P ("range");
    const int total = sl * range;

    auto pickNote = [&] (float rootBias)
    {
        if (rnd.nextFloat() < rootBias) return 0;
        const int d = rnd.nextInt (total);
        return (d / sl) * 12 + sc[(size_t) (d % sl)];
    };

    const int hits = juce::roundToInt (density * 16.0f);
    bool prevOn = false;

    for (int i = 0; i < 16; ++i)
    {
        Step s;
        switch (pat)
        {
            case 0: s.on = rnd.nextFloat() < density;                        s.note = pickNote (0.0f);  break;
            case 1: s.on = rnd.nextFloat() < density * ((i % 4 == 0) ? 1.0f : 0.8f);
                                                                              s.note = pickNote (0.4f);  break;
            case 2: s.on = (i % 4 == 0) || rnd.nextFloat() < density * 0.4f;  s.note = pickNote (0.7f);  break;
            case 3: s.on = rnd.nextFloat() < 0.5f + density * 0.5f;
                    s.note = ((i % total) / sl) * 12 + sc[(size_t) ((i % total) % sl)];                  break;
            case 4: s.on = ((i * hits) % 16) < hits;                          s.note = pickNote (0.3f);  break;
            default:s.on = (i % 4 == 2) || (i % 4 != 0 && rnd.nextFloat() < density * 0.35f);
                                                                              s.note = pickNote (0.7f);  break;
        }
        s.accent = rnd.nextFloat() < 0.2f;
        s.slide  = prevOn && rnd.nextFloat() < (pat == 1 ? 0.25f : 0.08f);
        prevOn = s.on;
        setStep (i, s);
    }
}

// Regenerates the pattern only when something that defines it has changed,
// so steps edited by hand stay put until you change pattern / seed / density etc.
void BleepProcessor::ensurePattern (int bar)
{
    static const int mutBars[] = { 0, 1, 2, 4, 8 };
    const int mb = mutBars[juce::jlimit (0, 4, (int) P ("mutate"))];
    const int seed = (int) P ("seed") + (mb > 0 ? juce::jmax (0, bar) / mb : 0);

    uint32_t h = 2166136261u;
    const int parts[] = { (int) P ("pattern"), seed, (int) (P ("density") * 1000.0f),
                          (int) P ("scale"), (int) P ("range") };
    for (int v : parts) h = (h ^ (uint32_t) v) * 16777619u;

    if (! haveGen.load() || h != lastGenKey.load())
    {
        generate (seed);
        lastGenKey.store (h);
        haveGen.store (true);
    }
}

void BleepProcessor::trigger (const Step& s, float baseNote, double stepSamples, float gateLen, float accAmt)
{
    targetFreq = 440.0f * std::pow (2.0f, (baseNote + (float) s.note - 69.0f) / 12.0f);
    gateSamples = (long long) (stepSamples * gateLen);

    if (s.slide && gate)           // legato: glide, don't retrigger
    {
        sliding = true;
        return;
    }
    sliding = false;
    freq = targetFreq;
    ampEnv = s.accent ? 1.0f : 1.0f - 0.4f * accAmt;
    accBoost = s.accent ? 1.0f + accAmt : 1.0f;
    fenv = 1.0f;
    gate = true;
}

void BleepProcessor::noteOn (int note, int velocity, bool playMode)
{
    for (int i = 0; i < heldCount; ++i)
        if (held[i] == note)
        {
            for (int j = i; j < heldCount - 1; ++j) held[j] = held[j + 1];
            --heldCount;
            break;
        }

    const bool wasHeld = heldCount > 0;
    if (heldCount < 16) held[heldCount++] = note;
    if (! playMode) return;

    targetFreq = midiToHz (note);
    if (wasHeld && gate)
    {
        sliding = true;                       // second key while holding one: glide
    }
    else
    {
        sliding = false;
        freq = targetFreq;
        ampEnv = 1.0f;
        fenv = 1.0f;
        accBoost = velocity >= 100 ? 1.0f + P ("accent") : 1.0f;   // hit hard = accent
    }
    gate = true;
    gateSamples = std::numeric_limits<long long>::max() / 2;
}

void BleepProcessor::noteOff (int note, bool playMode)
{
    for (int i = 0; i < heldCount; ++i)
        if (held[i] == note)
        {
            for (int j = i; j < heldCount - 1; ++j) held[j] = held[j + 1];
            --heldCount;
            break;
        }

    if (! playMode) return;

    if (heldCount == 0)
        gate = false;
    else
    {
        targetFreq = midiToHz (held[heldCount - 1]);
        sliding = true;
    }
}

int BleepProcessor::currentTranspose (bool playMode) const
{
    if (playMode || heldCount == 0) return 0;
    int lowest = 127;
    for (int i = 0; i < heldCount; ++i) lowest = juce::jmin (lowest, held[i]);
    return juce::jlimit (-24, 24, lowest - 60);     // middle C = no transpose
}

void BleepProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const int numSamples = buffer.getNumSamples();

    // merge the on-screen keyboard into the incoming MIDI
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);

    // --- clock
    const bool hostSync = P ("sync") > 0.5f;
    const bool playMode = P ("keys") < 0.5f;
    double bpm = P ("tempo");
    bool running = P ("run") > 0.5f;

    if (hostSync)
    {
        running = false;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                if (auto b = pos->getBpm()) bpm = *b;
                if (pos->getIsPlaying())
                {
                    running = true;
                    if (auto q = pos->getPpqPosition()) ppq = *q;
                }
            }
    }
    bpm = juce::jmax (20.0, bpm);

    if (! running)
    {
        lastIdx = -1;
        currentStep.store (-1);
        if (heldCount == 0) gate = false;
    }

    static const double rates[] = { 0.5, 0.25, 1.0 / 6.0, 0.125 };
    const double stepBeats = rates[juce::jlimit (0, 3, (int) P ("rate"))];
    const double stepSamples = stepBeats * 60.0 / bpm * sr;
    const double ppqInc = bpm / 60.0 / sr;

    const int len = juce::jlimit (4, 16, (int) P ("length"));
    const float baseNote = 12.0f * ((float) P ("octave") + 1.0f) + P ("root");

    ensurePattern ((int) std::floor (juce::jmax (0.0, ppq) / 4.0));

    // --- voice params
    const int wave = (int) P ("wave");
    const float cutoff = P ("cutoff"), res = P ("res"), envMod = P ("envmod");
    const float drive = P ("drive"), accAmt = P ("accent"), gateLen = P ("gate");
    const float gain = juce::Decibels::decibelsToGain (P ("volume")) * 0.5f;
    const float ampCoef = std::exp (-1.0f / ((float) sr * P ("decay") / 1000.0f / 3.0f));
    const float fCoef   = std::exp (-1.0f / ((float) sr * P ("fdecay") / 1000.0f / 3.0f));
    const float relCoef = std::exp (-1.0f / ((float) sr * 0.004f));
    const float glideCoef = 1.0f - std::exp (-1.0f / ((float) sr * P ("glide") / 1000.0f));

    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);

    auto midiIt = midi.begin();
    const auto midiEnd = midi.end();

    for (int n = 0; n < numSamples; ++n)
    {
        // MIDI events that are due
        while (midiIt != midiEnd && (*midiIt).samplePosition <= n)
        {
            const auto m = (*midiIt).getMessage();
            if (m.isNoteOn())
                noteOn (m.getNoteNumber(), (int) m.getVelocity(), playMode);
            else if (m.isNoteOff())
                noteOff (m.getNoteNumber(), playMode);
            else if (m.isAllNotesOff() || m.isAllSoundOff())
            {
                heldCount = 0;
                if (playMode) gate = false;
            }
            ++midiIt;
        }

        if (running)
        {
            const long long idx = (long long) std::floor (ppq / stepBeats + 1e-6);
            if (idx != lastIdx)
            {
                lastIdx = idx;
                ensurePattern ((int) std::floor (juce::jmax (0.0, ppq) / 4.0 + 1e-6));
                const int step = (int) (((idx % len) + len) % len);
                currentStep.store (step);
                const auto s = getStep (step);
                if (s.on && ! (playMode && heldCount > 0))
                    trigger (s, baseNote + (float) currentTranspose (playMode), stepSamples, gateLen, accAmt);
            }
            ppq += ppqInc;
        }

        if (gate && --gateSamples <= 0) gate = false;
        ampEnv *= gate ? ampCoef : relCoef;
        fenv *= fCoef;
        smoothAmp += (ampEnv - smoothAmp) * 0.02f;

        if (smoothAmp < 1.0e-5f && ! gate) continue;

        freq = sliding ? freq + (targetFreq - freq) * glideCoef : targetFreq;

        // oscillator
        const float dt = freq / (float) sr;
        phase += dt; if (phase >= 1.0f) phase -= 1.0f;
        float o;
        if (wave == 0)      o = 2.0f * phase - 1.0f - polyBlep (phase, dt);
        else if (wave == 1) { float p2 = phase + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
                              o = (phase < 0.5f ? 1.0f : -1.0f) + polyBlep (phase, dt) - polyBlep (p2, dt); }
        else                o = 4.0f * std::abs (phase - 0.5f) - 1.0f;

        // resonant low-pass (TPT state variable filter)
        const float fc = juce::jlimit (20.0f, 0.45f * (float) sr,
                                       cutoff * std::pow (2.0f, envMod * 4.0f * accBoost * fenv));
        const float g = std::tan (juce::MathConstants<float>::pi * fc / (float) sr);
        const float k = 2.0f - 1.95f * res;
        const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = o - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;

        const float y = std::tanh (v2 * (1.0f + drive * 6.0f)) * smoothAmp * gain;
        left[n] = right[n] = y;
    }
}

void BleepProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();

    juce::StringArray bits;
    for (auto& b : stepBits) bits.add (juce::String (b.load()));
    state.setProperty ("steps", bits.joinIntoString (","), nullptr);
    state.setProperty ("genKey", (juce::int64) lastGenKey.load(), nullptr);
    state.setProperty ("haveGen", haveGen.load(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void BleepProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (tree);

            auto steps = juce::StringArray::fromTokens (tree.getProperty ("steps").toString(), ",", "");
            if (steps.size() == 16)
            {
                for (int i = 0; i < 16; ++i)
                    stepBits[(size_t) i].store (steps[i].getIntValue());
                lastGenKey.store ((uint32_t) (juce::int64) tree.getProperty ("genKey"));
                haveGen.store ((bool) tree.getProperty ("haveGen"));
            }
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BleepProcessor(); }
