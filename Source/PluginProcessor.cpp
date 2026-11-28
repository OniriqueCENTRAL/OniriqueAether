#include "PluginProcessor.h"
#include "PluginEditor.h"

SoloProcessor::SoloProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undo, "SOLO", params::layout())
{
    auto raw = [this] (const juce::String& id) { return apvts.getRawParameterValue (id); };
    using namespace params;
    pAmount = raw (amount); pAtk = raw (attack); pRel = raw (release); pFrom = raw (from); pTo = raw (to); pCal = raw (squashCal);
    pIn = raw (input); pTrim = raw (wetTrim); pMix = raw (mix); pOut = raw (output); pLink = raw (link); pQuality = raw (quality);
    pStereo = raw (stereo); pDelta = raw (delta); pBypass = raw (bypass); pListen = raw (listen);
    for (int k = 0; k < 4; ++k) { pLvl[k] = raw (toneLevel[k]); pHz[k] = raw (toneFreq[k]); pOn[k] = raw (toneOn[k]); }
    apvts.state.setProperty ("preset", "INIT", nullptr);
    startTimerHz (10);
}

SoloProcessor::~SoloProcessor() { stopTimer(); }

bool SoloProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void SoloProcessor::configure()
{
    qualityNow = juce::roundToInt (pQuality->load());
    engine.prepare (rate, qualityNow, std::max (1, getMainBusNumOutputChannels()));
    setLatencySamples (engine.getLatency());
}

void SoloProcessor::prepareToPlay (double sampleRate, int)
{
#if SOLO_LICENCE
    license.refresh();
#endif
    rate = sampleRate;
    configure();
    ready.store (true);
}

// QUALITY a changé : le moteur est refait ici (fil des messages), audio suspendu le temps du changement
void SoloProcessor::timerCallback()
{
    if (! ready.load() || juce::roundToInt (pQuality->load()) == qualityNow) return;
    suspendProcessing (true);
    configure();
    suspendProcessing (false);
}

void SoloProcessor::setParam (const juce::String& id, float v)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    }
}

// WET TRIM « SET » : le son traité au niveau moyen de l'entrée (on compare une couleur, pas un volume)
void SoloProcessor::autoWetTrim()
{
    const float in = engine.inputLevelDb(), wet = engine.wetLevelDb();
    if (in < -80.0f || wet < -80.0f) return;
    undo.beginNewTransaction();
    setParam (params::wetTrim, juce::jlimit (-24.0f, 24.0f, pTrim->load() + (in - wet)));
}

// SQUASH CAL « SET » : la sensibilité du squash calée sur le niveau d'entrée (référence -18 dB)
void SoloProcessor::autoSquashCal()
{
    const float in = engine.inputLevelDb();
    if (in < -80.0f) return;
    undo.beginNewTransaction();
    setParam (params::squashCal, juce::jlimit (-24.0f, 24.0f, -18.0f - in));
}

aether::Settings SoloProcessor::read() const
{
    aether::Settings s;
    s.amount = pAmount->load();
    for (int k = 0; k < 4; ++k) { s.tones[k].level = pLvl[k]->load(); s.tones[k].hz = pHz[k]->load(); s.tones[k].on = pOn[k]->load() > 0.5f; }
    s.attack = pAtk->load(); s.release = pRel->load();
    s.from = pFrom->load(); s.to = pTo->load();
    s.squashCal = pCal->load(); s.inputDb = pIn->load(); s.wetTrimDb = pTrim->load();
    s.mix = pMix->load() / 100.0f; s.outputDb = pOut->load(); s.link = pLink->load() / 100.0f;
    s.stereo = juce::roundToInt (pStereo->load());
    s.delta = pDelta->load() > 0.5f;
    s.listen = juce::roundToInt (pListen->load()) - 1;
    s.bypass = pBypass->load() > 0.5f;
    return s;
}

void SoloProcessor::process (juce::AudioBuffer<float>& buffer, bool bypassed)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), ch = std::min (2, getMainBusNumOutputChannels());
    for (int c = 0; c < ch; ++c)
    {
        auto* s = buffer.getWritePointer (c);
        for (int i = 0; i < n; ++i)
            if (! std::isfinite (s[i])) s[i] = 0.0f;
    }
    for (int c = ch; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    auto s = read();
    if (bypassed) s.bypass = true;
    juce::AudioBuffer<float> main (buffer.getArrayOfWritePointers(), ch, n);
    engine.process (main, s, display);
#if SOLO_LICENCE
    license.process (main, getSampleRate(), isNonRealtime());
#endif
}

void SoloProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) { process (buffer, false); }
void SoloProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) { process (buffer, true); }

void SoloProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    presets.writeState (state);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void SoloProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    presets.readState (state);
    apvts.replaceState (state);
    undo.clearUndoHistory();
}

juce::AudioProcessorEditor* SoloProcessor::createEditor() { return new SoloEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SoloProcessor(); }
