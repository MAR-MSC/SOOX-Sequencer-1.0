#pragma once
#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <cmath>
#include <memory>
#include <vector>

// Everything for the user interface lives in this one header (Elektron-style look).

namespace ui
{
    inline const juce::Colour bg      { 0xFF141516 };
    inline const juce::Colour screen  { 0xFF060606 };
    inline const juce::Colour line    { 0xFF2C2E32 };
    inline const juce::Colour text    { 0xFFE6E8EB };
    inline const juce::Colour grey    { 0xFFA0A5AD };
    inline const juce::Colour orange  { 0xFFFF6A2B };
    inline const juce::Colour dim     { 0xFFC47A55 };
    inline const juce::Colour ledOff  { 0xFF2A1512 };
    inline const juce::Colour ledOn   { 0xFFFF3B1F };
    inline const juce::Colour keyA    { 0xFF2A2C30 };
    inline const juce::Colour keyB    { 0xFF33363B };
    inline const juce::Colour keyEdge { 0xFF393C41 };
    inline const juce::Colour bevel   { 0xFF1A1B1E };

    inline juce::Font sans (float h, bool bold = false, float kern = 0.0f)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), h,
                                              bold ? juce::Font::bold : juce::Font::plain))
                   .withExtraKerningFactor (kern);
    }

    inline juce::Font mono (float h)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, juce::Font::plain));
    }

    inline float textWidth (const juce::Font& f, const juce::String& t)
    {
        juce::GlyphArrangement ga;
        ga.addLineOfText (f, t, 0.0f, 0.0f);
        return ga.getBoundingBox (0, -1, true).getWidth();
    }

    inline void drawKey (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour fill,
                         juce::Colour edge, juce::Colour under)
    {
        g.setColour (under);
        g.fillRoundedRectangle (r, 4.0f);
        g.setColour (fill);
        g.fillRoundedRectangle (r.withTrimmedBottom (3.0f), 4.0f);
        g.setColour (edge);
        g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.0f);
    }

    inline void drawLed (juce::Graphics& g, juce::Rectangle<float> r, bool on)
    {
        if (on)
        {
            g.setColour (ledOn.withAlpha (0.30f));
            g.fillRoundedRectangle (r.expanded (3.0f), 4.0f);
        }
        g.setColour (on ? ledOn : ledOff);
        g.fillRoundedRectangle (r, 2.0f);
    }
}

//==============================================================================
class KnobLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (5.0f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const auto c = b.getCentre();

        g.setColour (juce::Colour (0xFF0B0B0C));
        g.fillEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r);
        g.setColour (juce::Colour (0xFF33363A));
        g.drawEllipse (c.x - r, c.y - r, 2.0f * r, 2.0f * r, 2.5f);

        const float r2 = r * 0.68f;
        g.setColour (juce::Colour (0xFF151617));
        g.fillEllipse (c.x - r2, c.y - r2, 2.0f * r2, 2.0f * r2);

        const float ang = startAngle + pos * (endAngle - startAngle);

        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r + 3.0f, r + 3.0f, 0.0f, startAngle, ang, true);
        g.setColour (ui::orange.withAlpha (0.9f));
        g.strokePath (arc, juce::PathStrokeType (2.0f));

        juce::Path p;
        p.addRoundedRectangle (-1.75f, -r + 3.0f, 3.5f, r * 0.42f, 1.5f);
        g.setColour (juce::Colour (0xFFF2F3F5));
        g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    }
};

//==============================================================================
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, const juce::String& label)
        : name (label)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                    juce::MathConstants<float>::pi * 2.75f, true);
        slider.setMouseDragSensitivity (160);
        addAndMakeVisible (slider);
        attach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, slider);
        slider.onValueChange = [this] { repaint(); };
    }

    void resized() override
    {
        slider.setBounds (getLocalBounds().removeFromTop (60).withSizeKeepingCentre (60, 60));
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds();
        b.removeFromTop (62);
        g.setColour (ui::grey);
        g.setFont (ui::sans (10.0f, true, 0.12f));
        g.drawText (name.toUpperCase(), b.removeFromTop (14), juce::Justification::centred);
        g.setColour (ui::orange);
        g.setFont (ui::mono (11.0f));
        g.drawText (slider.getTextFromValue (slider.getValue()).toUpperCase(),
                    b.removeFromTop (14), juce::Justification::centred);
    }

private:
    juce::String name;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
};

//==============================================================================
// Small grey key with a label (NEW / CLEAR / PLAY)
class TextKey : public juce::Component
{
public:
    explicit TextKey (juce::String t) : label (std::move (t))
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    std::function<void()> onClick;
    bool lit = false;

    void paint (juce::Graphics& g) override
    {
        ui::drawKey (g, getLocalBounds().toFloat().reduced (0.5f), ui::keyA, ui::keyEdge, ui::bevel);
        g.setColour (lit ? ui::orange : ui::text);
        g.setFont (ui::sans (10.0f, true, 0.12f));
        g.drawText (label.toUpperCase(), getLocalBounds(), juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }

private:
    juce::String label;
};

//==============================================================================
// One of the pattern keys (Random / Acid / ...): LED above, key below
class OptionKey : public juce::Component
{
public:
    OptionKey (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, int option, const juce::String& label)
        : index (option), label (label)
    {
        attach = std::make_unique<juce::ParameterAttachment> (*apvts.getParameter (id),
                    [this] (float v) { current = (int) std::lround (v); repaint(); });
        attach->sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        ui::drawLed (g, { b.getCentreX() - 8.0f, 2.0f, 16.0f, 5.0f }, current == index);
        ui::drawKey (g, b.withTop (12.0f).reduced (1.0f, 0.0f), ui::keyA, ui::keyEdge, ui::bevel);
        g.setColour (ui::text);
        g.setFont (ui::sans (11.0f, true, 0.14f));
        g.drawText (label.toUpperCase(), b.withTop (12.0f).toNearestInt(), juce::Justification::centred);
    }

    void mouseDown (const juce::MouseEvent&) override { attach->setValueAsCompleteGesture ((float) index); }

private:
    int index, current = -1;
    juce::String label;
    std::unique_ptr<juce::ParameterAttachment> attach;
};

//==============================================================================
// Caption + value for a choice or integer parameter. Click = next, right-click /
// shift-click = previous, mouse wheel = step.
class ParamCell : public juce::Component
{
public:
    ParamCell (juce::AudioProcessorValueTreeState& apvts, const juce::String& id, const juce::String& caption)
        : param (apvts.getParameter (id)), cap (caption)
    {
        attach = std::make_unique<juce::ParameterAttachment> (*param, [this] (float) { repaint(); });
        attach->sendInitialUpdate();
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds();
        g.setColour (ui::dim);
        g.setFont (ui::sans (10.0f, true, 0.16f));
        g.drawText (cap.toUpperCase(), b.removeFromTop (16), juce::Justification::centredLeft);
        g.setColour (ui::orange);
        g.setFont (ui::mono (13.0f));
        g.drawText (param->getText (param->getValue(), 24), b, juce::Justification::centredLeft);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        step ((e.mods.isPopupMenu() || e.mods.isShiftDown()) ? -1 : 1);
    }

    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& d) override
    {
        if (d.deltaY != 0.0f) step (d.deltaY > 0.0f ? 1 : -1);
    }

private:
    void step (int dir)
    {
        const auto& r = param->getNormalisableRange();
        const int n = juce::jmax (1, param->getNumSteps());
        const int cur = juce::roundToInt (param->convertFrom0to1 (param->getValue()) - r.start);
        const int next = ((cur + dir) % n + n) % n;
        attach->setValueAsCompleteGesture (r.start + (float) next);
    }

    juce::RangedAudioParameter* param;
    juce::String cap;
    std::unique_ptr<juce::ParameterAttachment> attach;
};

//==============================================================================
// Draws the actual waveform for the chosen oscillator, with Saw / Square / Tri tabs.
class WaveScope : public juce::Component
{
public:
    explicit WaveScope (juce::AudioProcessorValueTreeState& apvts)
    {
        attach = std::make_unique<juce::ParameterAttachment> (*apvts.getParameter ("wave"),
                    [this] (float v) { wave = (int) std::lround (v); repaint(); });
        attach->sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds();
        auto tabs = b.removeFromBottom (24);
        auto area = b.withTrimmedBottom (6).toFloat();

        // grid
        g.setColour (ui::line.withAlpha (0.55f));
        g.drawHorizontalLine ((int) area.getCentreY(), area.getX(), area.getRight());
        g.drawVerticalLine ((int) (area.getX() + area.getWidth() * 0.25f), area.getY(), area.getBottom());
        g.drawVerticalLine ((int) (area.getX() + area.getWidth() * 0.75f), area.getY(), area.getBottom());

        // two cycles of the real waveform
        juce::Path p;
        const int N = 400;
        const float top = area.getY() + 6.0f, h = area.getHeight() - 12.0f;
        for (int i = 0; i <= N; ++i)
        {
            const float t = (float) i / (float) N * 2.0f;
            const float ph = t - std::floor (t);
            float v;
            if (wave == 0)      v = 2.0f * ph - 1.0f;
            else if (wave == 1) v = ph < 0.5f ? 1.0f : -1.0f;
            else                v = 4.0f * std::abs (ph - 0.5f) - 1.0f;
            const float x = area.getX() + area.getWidth() * (float) i / (float) N;
            const float y = top + h * (1.0f - (v * 0.5f + 0.5f));
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (ui::orange);
        g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved));

        // tabs
        static const char* names[] = { "Saw", "Square", "Tri" };
        const int tw = tabs.getWidth() / 3;
        for (int i = 0; i < 3; ++i)
        {
            auto r = juce::Rectangle<int> (tabs.getX() + i * tw, tabs.getY() + 2, tw - 6, 20);
            const bool on = (i == wave);
            g.setColour (on ? ui::orange : juce::Colour (0xFF1A100C));
            g.fillRoundedRectangle (r.toFloat(), 3.0f);
            g.setColour (on ? ui::screen : ui::dim);
            g.setFont (ui::mono (10.0f));
            g.drawText (juce::String (names[i]).toUpperCase(), r, juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto tabs = getLocalBounds().removeFromBottom (24);
        if (! tabs.contains (e.getPosition())) return;
        const int tw = tabs.getWidth() / 3;
        const int i = juce::jlimit (0, 2, (e.x - tabs.getX()) / juce::jmax (1, tw));
        attach->setValueAsCompleteGesture ((float) i);
    }

private:
    int wave = 0;
    std::unique_ptr<juce::ParameterAttachment> attach;
};

//==============================================================================
// Bars showing each step's note; click or drag a bar to change its note
class NotesView : public juce::Component
{
public:
    explicit NotesView (BleepProcessor& p) : proc (p) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }

    void paint (juce::Graphics& g) override
    {
        const int maxS = maxSemis();
        const float w = (float) getWidth() / 16.0f;
        const int cur = proc.getCurrentStep();

        for (int i = 0; i < 16; ++i)
        {
            const auto s = proc.getStep (i);
            const float f = 0.18f + 0.82f * juce::jlimit (0.0f, 1.0f, (float) s.note / (float) maxS);
            const float h = f * (float) (getHeight() - 4);
            juce::Rectangle<float> bar (w * (float) i + 1.5f, (float) (getHeight() - 4) - h, w - 3.0f, h);

            g.setColour (s.on ? (s.accent ? juce::Colour (0xFFFFC2A3) : ui::orange) : juce::Colour (0xFF3A1D12));
            g.fillRect (bar);

            if (i == cur)
            {
                g.setColour (juce::Colours::white);
                g.fillRect (w * (float) i + 1.5f, (float) getHeight() - 2.0f, w - 3.0f, 2.0f);
            }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override { edit (e); }
    void mouseDrag (const juce::MouseEvent& e) override { edit (e); }

private:
    int maxSemis() const
    {
        return 12 * juce::jmax (1, (int) proc.apvts.getRawParameterValue ("range")->load());
    }

    void edit (const juce::MouseEvent& e)
    {
        const int i = juce::jlimit (0, 15, (int) ((float) e.x / ((float) getWidth() / 16.0f)));
        const float f = juce::jlimit (0.0f, 1.0f, 1.0f - (float) e.y / (float) getHeight());
        const int semis = juce::roundToInt (juce::jmax (0.0f, (f - 0.18f) / 0.82f) * (float) maxSemis());
        auto s = proc.getStep (i);
        s.note = proc.quantizeToScale (semis);
        proc.setStep (i, s);
        repaint();
    }

    BleepProcessor& proc;
};

//==============================================================================
// One of the 16 trig keys. Click = on/off. Right-click (or ctrl-click) cycles
// plain -> accent -> slide -> plain.
class StepKey : public juce::Component
{
public:
    StepKey (BleepProcessor& p, int i) : proc (p), index (i)
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void refresh()
    {
        const int bits = proc.getStep (index).pack();
        const bool play = proc.getCurrentStep() == index;
        if (bits != cachedBits || play != cachedPlay)
        {
            cachedBits = bits;
            cachedPlay = play;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto s = proc.getStep (index);
        const bool play = proc.getCurrentStep() == index;
        auto b = getLocalBounds().toFloat().reduced (3.0f, 0.0f);

        ui::drawLed (g, { b.getCentreX() - 8.0f, 2.0f, 16.0f, 5.0f }, s.on);

        auto key = b.withTop (12.0f).withHeight (64.0f);
        if (play)
            ui::drawKey (g, key, juce::Colour (0xFFEDEFF2), juce::Colours::white, juce::Colour (0xFFB8BCC4));
        else
            ui::drawKey (g, key, ((index / 4) % 2 == 1) ? ui::keyB : ui::keyA, ui::keyEdge, ui::bevel);

        g.setColour (ui::grey);
        g.setFont (ui::sans (10.0f, true));
        g.drawText (juce::String (index + 1), getLocalBounds().withTop (78).withHeight (14), juce::Justification::centred);

        if (s.on && (s.accent || s.slide))
        {
            g.setColour (ui::orange);
            g.setFont (ui::sans (10.0f, true, 0.08f));
            g.drawText (s.accent ? "ACC" : "SLD", getLocalBounds().withTop (91).withHeight (13), juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        auto s = proc.getStep (index);
        if (e.mods.isPopupMenu() || e.mods.isCtrlDown())
        {
            if (! s.on)                       { s.on = true; s.accent = false; s.slide = false; }
            else if (! s.accent && ! s.slide) { s.accent = true; }
            else if (s.accent)                { s.accent = false; s.slide = true; }
            else                              { s.slide = false; }
        }
        else
        {
            s.on = ! s.on;
        }
        proc.setStep (index, s);
        repaint();
    }

private:
    BleepProcessor& proc;
    int index;
    int cachedBits = -1;
    bool cachedPlay = false;
};

//==============================================================================
class BleepEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit BleepEditor (BleepProcessor& p)
        : juce::AudioProcessorEditor (&p), proc (p),
          scope (p.apvts), notes (p),
          newKey ("New"), clearKey ("Clear"), playKey ("Play"),
          keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        setLookAndFeel (&lnf);

        addAndMakeVisible (scope);
        addAndMakeVisible (notes);

        static const char* patternNames[] = { "Random", "Acid", "Pulse", "Arp", "Euclid", "Offbeat" };
        for (int i = 0; i < 6; ++i)
        {
            patternKeys.push_back (std::make_unique<OptionKey> (proc.apvts, "pattern", i, patternNames[i]));
            addAndMakeVisible (*patternKeys.back());
        }

        static const char* cellIds[][2] = {
            { "root", "Root" }, { "scale", "Scale" }, { "octave", "Octave" }, { "range", "Range" },
            { "rate", "Rate" }, { "sync", "Clock" },  { "mutate", "Mutate" }, { "keys", "Keys" } };
        for (auto& c : cellIds)
        {
            cells.push_back (std::make_unique<ParamCell> (proc.apvts, c[0], c[1]));
            addAndMakeVisible (*cells.back());
        }

        auto addKnobs = [this] (std::vector<std::unique_ptr<Knob>>& list,
                                std::initializer_list<std::pair<const char*, const char*>> defs)
        {
            for (auto& d : defs)
            {
                list.push_back (std::make_unique<Knob> (proc.apvts, d.first, d.second));
                addAndMakeVisible (*list.back());
            }
        };
        addKnobs (seqKnobs,   { { "density", "Density" }, { "seed", "Seed" }, { "length", "Length" }, { "tempo", "Tempo" } });
        addKnobs (filterKnobs,{ { "cutoff", "Cutoff" }, { "res", "Reson" }, { "envmod", "Env mod" }, { "fdecay", "Decay" } });
        addKnobs (voiceKnobs, { { "decay", "Decay" }, { "gate", "Gate" }, { "accent", "Accent" },
                                { "glide", "Slide" }, { "drive", "Drive" } });

        volSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        volSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        volSlider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                       juce::MathConstants<float>::pi * 2.75f, true);
        addAndMakeVisible (volSlider);
        volAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "volume", volSlider);
        volSlider.onValueChange = [this] { repaint (volTextArea); };

        for (int i = 0; i < 16; ++i)
        {
            steps.push_back (std::make_unique<StepKey> (proc, i));
            addAndMakeVisible (*steps.back());
        }

        newKey.onClick = [this] { setParam ("seed", (float) juce::Random::getSystemRandom().nextInt (1000)); };
        clearKey.onClick = [this] { proc.clearPattern(); };
        playKey.onClick = [this]
        {
            if (auto* p = proc.apvts.getParameter ("run"))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
                p->endChangeGesture();
            }
        };
        addAndMakeVisible (newKey);
        addAndMakeVisible (clearKey);
        addAndMakeVisible (playKey);

        runAttach = std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter ("run"),
                        [this] (float v) { playKey.lit = v > 0.5f; playKey.repaint(); });
        runAttach->sendInitialUpdate();

        stepLabel.setFont (ui::mono (11.0f));
        stepLabel.setColour (juce::Label::textColourId, ui::orange);
        stepLabel.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (stepLabel);

        // MIDI keyboard: mouse, plus the computer keyboard (A W S E D F T G Y H U J K ...)
        keyboard.setAvailableRange (36, 83);
        keyboard.setLowestVisibleKey (36);
        keyboard.setKeyWidth (32.0f);
        keyboard.setScrollButtonsVisible (false);
        keyboard.setOctaveForMiddleC (4);
        keyboard.setKeyPressBaseOctave (4);
        keyboard.setVelocity (0.8f, true);
        keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xFFE9EBEE));
        keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xFF1B1C1F));
        keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xFF393C41));
        keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, ui::orange.withAlpha (0.85f));
        keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, ui::orange.withAlpha (0.25f));
        keyboard.setColour (juce::MidiKeyboardComponent::textLabelColourId, juce::Colour (0xFF55595F));
        keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (keyboard);

        addMouseListener (this, true);   // so a click anywhere gives the keyboard focus for typing notes

        setSize (960, 780);
        startTimerHz (30);
    }

    ~BleepEditor() override
    {
        stopTimer();
        setLookAndFeel (nullptr);
    }

    void mouseDown (const juce::MouseEvent&) override { keyboard.grabKeyboardFocus(); }

    //==========================================================================
    void paint (juce::Graphics& g) override
    {
        g.fillAll (ui::bg);

        // title
        const auto titleFont = ui::sans (20.0f, true, 0.2f);
        g.setColour (ui::text);
        g.setFont (titleFont);
        g.drawText ("SAAX SEQUENCER", titleArea, juce::Justification::centredLeft);
        const int tw = (int) std::ceil (ui::textWidth (titleFont, "SAAX SEQUENCER")) + 16;
        g.setColour (ui::grey);
        g.setFont (ui::sans (11.0f, false, 0.18f));
        g.drawText ("PATTERN SYNTH", titleArea.withTrimmedLeft (tw), juce::Justification::centredLeft);

        // volume read-out
        g.setColour (ui::grey);
        g.setFont (ui::sans (10.0f, true, 0.18f));
        g.drawText ("VOLUME", volTextArea.withTrimmedBottom (volTextArea.getHeight() / 2), juce::Justification::centredRight);
        g.setColour (ui::orange);
        g.setFont (ui::mono (12.0f));
        g.drawText (volSlider.getTextFromValue (volSlider.getValue()).toUpperCase(),
                    volTextArea.withTrimmedTop (volTextArea.getHeight() / 2), juce::Justification::centredRight);

        // display panel
        g.setColour (ui::screen);
        g.fillRoundedRectangle (displayArea.toFloat(), 6.0f);
        g.setColour (ui::line);
        g.drawRoundedRectangle (displayArea.toFloat().reduced (0.5f), 6.0f, 1.0f);
        g.drawVerticalLine (displayArea.getX() + 220, (float) displayArea.getY(), (float) displayArea.getBottom());
        g.drawVerticalLine (displayArea.getX() + 620, (float) displayArea.getY(), (float) displayArea.getBottom());

        g.setColour (ui::dim);
        g.setFont (ui::sans (10.0f, true, 0.2f));
        g.drawText ("OSCILLATOR", displayArea.getX() + 18, displayArea.getY() + 10, 180, 14, juce::Justification::centredLeft);
        g.drawText ("NOTES", displayArea.getX() + 638, displayArea.getY() + 10, 180, 14, juce::Justification::centredLeft);

        drawHeader (g, "Sequence", seqHdr);
        drawHeader (g, "Filter", filterHdr);
        drawHeader (g, "Voice", voiceHdr);
        drawHeader (g, "Trig sequencer", trigHdr);
        drawHeader (g, "Keyboard", keysHdr);
    }

    void resized() override
    {
        auto area = getLocalBounds().reduced (32, 24);

        // header
        auto header = area.removeFromTop (52);
        volSlider.setBounds (header.removeFromRight (52).withSizeKeepingCentre (48, 48));
        volTextArea = header.removeFromRight (110);
        titleArea = header;
        area.removeFromTop (8);

        // display panel
        displayArea = area.removeFromTop (150);
        auto d = displayArea;
        auto scopeArea = d.removeFromLeft (220).reduced (18, 10);
        auto gridArea  = d.removeFromLeft (400).reduced (18, 12);
        auto notesArea = d.reduced (18, 10);

        scope.setBounds (scopeArea.withTrimmedTop (18));
        notes.setBounds (notesArea.withTrimmedTop (18));

        const int cw = gridArea.getWidth() / 4;
        const int ch = gridArea.getHeight() / 2;
        for (size_t i = 0; i < cells.size(); ++i)
        {
            const int col = (int) i % 4, row = (int) i / 4;
            cells[i]->setBounds (gridArea.getX() + col * cw, gridArea.getY() + row * ch + 8, cw - 6, 40);
        }

        // pattern keys
        area.removeFromTop (22);
        auto pk = area.removeFromTop (48);
        const int pw = (pk.getWidth() - 5 * 8) / 6;
        for (size_t i = 0; i < patternKeys.size(); ++i)
            patternKeys[i]->setBounds (pk.getX() + (int) i * (pw + 8), pk.getY(), pw, pk.getHeight());

        // knob groups
        area.removeFromTop (22);
        auto groups = area.removeFromTop (118);
        const int gap = 28;
        const int unit = (groups.getWidth() - 2 * gap) / 13;   // widths 4 : 4 : 5
        auto g1 = groups.removeFromLeft (unit * 4);  groups.removeFromLeft (gap);
        auto g2 = groups.removeFromLeft (unit * 4);  groups.removeFromLeft (gap);
        auto g3 = groups;

        seqHdr = g1.removeFromTop (16);    g1.removeFromTop (10);
        filterHdr = g2.removeFromTop (16); g2.removeFromTop (10);
        voiceHdr = g3.removeFromTop (16);  g3.removeFromTop (10);

        auto place = [] (std::vector<std::unique_ptr<Knob>>& list, juce::Rectangle<int> r)
        {
            const int w = r.getWidth() / (int) list.size();
            for (auto& k : list) k->setBounds (r.removeFromLeft (w));
        };
        place (seqKnobs, g1);
        place (filterKnobs, g2);
        place (voiceKnobs, g3);

        // trig sequencer
        area.removeFromTop (20);
        auto trigRow = area.removeFromTop (26);
        playKey.setBounds (trigRow.removeFromRight (64));   trigRow.removeFromRight (8);
        clearKey.setBounds (trigRow.removeFromRight (64));  trigRow.removeFromRight (8);
        newKey.setBounds (trigRow.removeFromRight (64));    trigRow.removeFromRight (12);
        stepLabel.setBounds (trigRow.removeFromRight (100));
        trigHdr = trigRow.withTrimmedRight (8);

        area.removeFromTop (8);
        auto stepRow = area.removeFromTop (104);
        const int sw = 53, sgap = 12;
        const int total = 16 * sw + 3 * sgap;
        const int x0 = stepRow.getX() + (stepRow.getWidth() - total) / 2;
        for (int i = 0; i < 16; ++i)
            steps[(size_t) i]->setBounds (x0 + i * sw + (i / 4) * sgap, stepRow.getY(), sw, stepRow.getHeight());

        // keyboard
        area.removeFromTop (20);
        keysHdr = area.removeFromTop (16);
        area.removeFromTop (8);
        keyboard.setBounds (area.removeFromTop (juce::jmin (96, area.getHeight())));
    }

private:
    void timerCallback() override
    {
        for (auto& s : steps) s->refresh();
        notes.repaint();

        const int cur = proc.getCurrentStep();
        const int len = (int) proc.apvts.getRawParameterValue ("length")->load();
        stepLabel.setText (cur >= 0 ? "STEP " + juce::String (cur + 1) + " / " + juce::String (len)
                                    : juce::String ("STOPPED"),
                           juce::dontSendNotification);
    }

    void setParam (const char* id, float value)
    {
        if (auto* p = proc.apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        }
    }

    static void drawHeader (juce::Graphics& g, const juce::String& title, juce::Rectangle<int> r)
    {
        const auto f = ui::sans (10.0f, true, 0.2f);
        const auto t = title.toUpperCase();
        const int w = (int) std::ceil (ui::textWidth (f, t)) + 4;
        g.setColour (ui::grey);
        g.setFont (f);
        g.drawText (t, r.withWidth (w), juce::Justification::centredLeft);
        g.setColour (ui::line);
        g.fillRect (r.getX() + w + 10, r.getCentreY(), juce::jmax (0, r.getWidth() - w - 10), 1);
    }

    KnobLookAndFeel lnf;          // declared first, destroyed last
    BleepProcessor& proc;

    WaveScope scope;
    NotesView notes;
    std::vector<std::unique_ptr<OptionKey>> patternKeys;
    std::vector<std::unique_ptr<ParamCell>> cells;
    std::vector<std::unique_ptr<Knob>> seqKnobs, filterKnobs, voiceKnobs;
    std::vector<std::unique_ptr<StepKey>> steps;
    TextKey newKey, clearKey, playKey;
    juce::Label stepLabel;
    juce::Slider volSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> volAttach;
    std::unique_ptr<juce::ParameterAttachment> runAttach;
    juce::MidiKeyboardComponent keyboard;

    juce::Rectangle<int> titleArea, volTextArea, displayArea, seqHdr, filterHdr, voiceHdr, trigHdr, keysHdr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BleepEditor)
};
