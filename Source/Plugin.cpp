#include "Plugin.h"

static juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "intensity", 1 }, "Intensity", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return v <= 0.1f ? String ("Off") : String (roundToInt (v)); })));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "pattern", 1 }, "Pattern", StringArray { "Stutter", "Reverse", "Jump", "Roll", "Broken", "Chaos" }, 0));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "variation", 1 }, "Variation", 1, 128, 1));
    return l;
}

ScatterProcessor::ScatterProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo()).withOutput ("Output", juce::AudioChannelSet::stereo())),
      state (*this, nullptr, "SCATTER", layout())
{
    intensity = dynamic_cast<juce::AudioParameterFloat*> (state.getParameter ("intensity"));
    pattern   = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter ("pattern"));
    variation = dynamic_cast<juce::AudioParameterInt*> (state.getParameter ("variation"));
}

bool ScatterProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto o = b.getMainOutputChannelSet();
    return o == b.getMainInputChannelSet() && (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo());
}

void ScatterProcessor::prepareToPlay (double sampleRate, int) { engine.prepare (sampleRate); playingStep = -1; }

void ScatterProcessor::processBlock (juce::AudioBuffer<float>& audio, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int channels = juce::jmin (audio.getNumChannels(), 2), n = audio.getNumSamples();
    if (channels == 0 || n == 0) return;

    juce::Optional<juce::AudioPlayHead::PositionInfo> info;
    if (auto* head = getPlayHead()) info = head->getPosition();

    const auto ppq = info ? info->getPpqPosition() : juce::Optional<double>();
    const auto bpm = info ? info->getBpm() : juce::Optional<double>();
    if (! info || ! info->getIsPlaying() || ! ppq || ! bpm || *bpm <= 0.0)
    {
        engine.reset();                     // stopped: pass the audio through untouched
        playingStep = -1;
        return;
    }

    engine.setTempo (*bpm);
    engine.set (pattern->getIndex(), intensity->get() * 0.01, variation->get());

    // Measure from a bar line in the song. The grid is always 16 sixteenths long.
    const double origin = info->getPpqPositionOfLastBarStart() ? std::fmod (*info->getPpqPositionOfLastBarStart(), 4.0) : 0.0;
    const double songPos = (*ppq - origin) * 60.0 / juce::jmax (scatter::Engine::minBpm, *bpm) * getSampleRate();

    engine.process (audio.getWritePointer (0), channels > 1 ? audio.getWritePointer (1) : nullptr, n, songPos);
    playingStep = engine.currentStep();
    playingBar = engine.songBar();
}

void ScatterProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = state.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void ScatterProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (state.state.getType())) state.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ScatterProcessor(); }
