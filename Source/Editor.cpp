#include "Plugin.h"

namespace
{
const juce::Colour panel (0xff0b0c0b), raised (0xff191b19), edge (0xff333733), unlit (0xff343a35), text (0xfff1f5f1), lit (0xff2bff5e);

juce::Font font (float h) { return juce::Font (juce::FontOptions (h, juce::Font::bold)); }

struct Look : juce::LookAndFeel_V4
{
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
        const auto c = area.getCentre(); const float r = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
        for (int i = 0; i <= 30; ++i)
        {
            const float t = (float) i / 30.0f, a = a0 + t * (a1 - a0);
            const bool on = pos > 0.001f && t <= pos + 0.001f;
            g.setColour (on ? lit : unlit);
            g.drawLine ({ c.getPointOnCircumference (r * 0.88f, a), c.getPointOnCircumference (r * 0.985f, a) }, 5.0f);
        }
        const float k = r * 0.76f;
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (juce::Rectangle<float> (k * 2, k * 2).withCentre (c.translated (0, 7)));
        g.setGradientFill ({ juce::Colour (0xff4a4e4a), c.x, c.y - k, juce::Colour (0xff1b1d1b), c.x, c.y + k, false });
        g.fillEllipse (juce::Rectangle<float> (k * 2, k * 2).withCentre (c));
        g.setColour (juce::Colour (0xff272a27)); g.fillEllipse (juce::Rectangle<float> (k * 1.66f, k * 1.66f).withCentre (c));
        const float a = a0 + pos * (a1 - a0);
        juce::Path p; p.startNewSubPath (c.getPointOnCircumference (k * 0.42f, a)); p.lineTo (c.getPointOnCircumference (k * 0.76f, a));
        g.setColour (text); g.strokePath (p, { 8.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
        if (s.hasKeyboardFocus (false)) { g.setColour (text.withAlpha (0.4f)); g.drawEllipse (juce::Rectangle<float> (k * 2, k * 2).withCentre (c).reduced (1.0f), 1.5f); }
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced (1.0f); const bool on = b.getToggleState();
        g.setColour (on ? lit.brighter (down ? 0.3f : 0.0f) : raised.brighter (down ? 0.25f : over ? 0.1f : 0.0f)); g.fillRoundedRectangle (r, 6.0f);
        g.setColour (on ? lit : edge); g.drawRoundedRectangle (r, 6.0f, 1.5f);
    }
    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        g.setColour (b.getToggleState() ? panel : text); g.setFont (font (16.0f));
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
    }
};
}

class ScatterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ScatterEditor (ScatterProcessor& p) : AudioProcessorEditor (p), proc (p), attachment (*p.intensity, knob)
    {
        setLookAndFeel (&look);
        knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        knob.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        knob.setDoubleClickReturnValue (true, 0.0);
        knob.setTitle ("Intensity");
        addAndMakeVisible (knob);
        for (int i = 0; i < scatter::numPatterns; ++i)
        {
            auto& b = buttons[i];
            b.setButtonText (proc.pattern->choices[i]);
            b.onClick = [this, i] { choose (i); };
            addAndMakeVisible (b);
        }
        timerCallback();
        setSize (380, 560);
        startTimerHz (30);
    }
    ~ScatterEditor() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (panel);
        g.setColour (text); g.setFont (font (30.0f)); g.drawText ("SCATTER", 0, 18, getWidth(), 36, juce::Justification::centred);
        g.setFont (font (18.0f));
        const int v = juce::roundToInt (proc.intensity->get());
        g.drawText (v == 0 ? juce::String ("Off") : "Intensity " + juce::String (v) + "%", 0, 342, getWidth(), 24, juce::Justification::centred);

        const float gap = 4.0f, w = ((float) getWidth() - 48.0f - gap * 15.0f) / 16.0f;
        for (int i = 0; i < 16; ++i)
        {
            g.setColour (i == step ? text : plan[i].kind != scatter::Kind::none ? lit : i % 4 == 0 ? unlit : raised);
            g.fillRoundedRectangle (24.0f + (float) i * (w + gap), 384.0f, w, 16.0f, 3.0f);
        }
    }

    void resized() override
    {
        knob.setBounds (getWidth() / 2 - 135, 66, 270, 270);
        const int w = (getWidth() - 48 - 20) / 3;
        for (int i = 0; i < scatter::numPatterns; ++i) buttons[i].setBounds (24 + (i % 3) * (w + 10), 420 + (i / 3) * 60, w, 50);
    }

private:
    static void change (juce::RangedAudioParameter& p, float value) { p.beginChangeGesture(); p.setValueNotifyingHost (p.convertTo0to1 (value)); p.endChangeGesture(); }

    // Pressing the selected pattern again gives a new variation of it.
    void choose (int i)
    {
        if (i != proc.pattern->getIndex()) change (*proc.pattern, (float) i);
        else
        {
            int v = 1 + juce::Random::getSystemRandom().nextInt (127);
            if (v >= proc.variation->get()) ++v;
            change (*proc.variation, (float) v);
        }
        timerCallback();
    }

    void timerCallback() override
    {
        scatter::makePlan (plan, proc.pattern->getIndex(), proc.intensity->get() * 0.01,
                           scatter::layoutFor (proc.pattern->getIndex(), proc.variation->get(), proc.playingBar));
        step = proc.playingStep;
        for (int i = 0; i < scatter::numPatterns; ++i) buttons[i].setToggleState (i == proc.pattern->getIndex(), juce::dontSendNotification);
        repaint();
    }

    ScatterProcessor& proc;
    Look look;
    juce::Slider knob;
    juce::SliderParameterAttachment attachment;
    juce::TextButton buttons[scatter::numPatterns];
    scatter::Plan plan;
    int step = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScatterEditor)
};

juce::AudioProcessorEditor* ScatterProcessor::createEditor() { return new ScatterEditor (*this); }
