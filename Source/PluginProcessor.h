#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "Presets.h"
#include "dsp/AetherEngine.h"
#if SOLO_LICENCE
 #include "License/LicenseGuard.h"
#endif

#define SOLO_NAME "ONIRIQUE AETHER"
#define SOLO_SLUG "onirique-aether"

//==============================================================================
//  ONIRIQUE AETHER : le processeur. Mono ou stéréo. La latence déclarée est celle du mode QUALITY en service (NORMAL,
//  HIGH, ou 0 en LOW LATENCY) ; quand QUALITY change, le moteur est refait sur le fil des messages (audio suspendu le
//  temps du changement) et la nouvelle latence est déclarée au DAW.
//==============================================================================
class SoloProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    SoloProcessor();
    ~SoloProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter (params::bypass); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return SOLO_NAME; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // les calibrages automatiques (boutons SET), fil des messages
    void autoWetTrim();
    void autoSquashCal();

    aether::Display display;
    double sampleRate() const noexcept { return rate > 0.0 ? rate : 48000.0; }
    int latencySamples() const noexcept { return engine.getLatency(); }

    juce::UndoManager undo { 30000, 60 };
    juce::AudioProcessorValueTreeState apvts;
    onirique::PresetBank presets { apvts, "AETHER", solopresets::stockPresets(), solopresets::tagNames(), params::notStored() };
#if SOLO_LICENCE
    onirique::license::Guard license { SOLO_SLUG };
#endif

private:
    void process (juce::AudioBuffer<float>&, bool bypassed);
    void timerCallback() override;
    aether::Settings read() const;
    void configure();
    void setParam (const juce::String& id, float v);

    aether::Engine engine;
    double rate = 0.0;
    int qualityNow = -1;
    std::atomic<bool> ready { false };
    std::atomic<float> *pAmount = nullptr, *pAtk = nullptr, *pRel = nullptr, *pFrom = nullptr, *pTo = nullptr, *pCal = nullptr, *pIn = nullptr,
                       *pTrim = nullptr, *pMix = nullptr, *pOut = nullptr, *pLink = nullptr, *pQuality = nullptr, *pStereo = nullptr,
                       *pDelta = nullptr, *pBypass = nullptr, *pListen = nullptr;
    std::atomic<float> *pLvl[4] {}, *pHz[4] {}, *pOn[4] {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SoloProcessor)
};
