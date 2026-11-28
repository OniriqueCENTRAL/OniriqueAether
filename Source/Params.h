#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

//==============================================================================
//  Les réglages d'ONIRIQUE AETHER (chacun branché sur le moteur, dsp/AetherEngine.h) :
//    AMOUNT 0-10        l'intensité du remodelage ; au-dessus de 7, le SQUASH (compression fréquentielle)
//    LOW / LOW MID / HIGH MID / HIGH   la cible tonale (-10..+10, pas des dB), leur fréquence de référence, marche / arrêt
//    ATTACK / RELEASE   la vitesse des corrections (0 rapide .. 100 lent)
//    FROM / TO          la zone traitée
//    SQUASH CAL, INPUT, WET TRIM, MIX, OUTPUT, LINK, QUALITY, STEREO, DELTA, BYPASS, écoute de bande (LISTEN)
//==============================================================================
namespace params
{
inline const juce::String amount = "amount", attack = "attack", release = "release", from = "from", to = "to";
inline const juce::String toneLevel[4] { "lowLevel", "lowMidLevel", "highMidLevel", "highLevel" };
inline const juce::String toneFreq[4] { "lowFreq", "lowMidFreq", "highMidFreq", "highFreq" };
inline const juce::String toneOn[4] { "lowOn", "lowMidOn", "highMidOn", "highOn" };
inline const juce::String squashCal = "squashCal", input = "input", wetTrim = "wetTrim", mix = "mix", output = "output", link = "link";
inline const juce::String quality = "quality", stereo = "stereo", delta = "delta", bypass = "bypass", listen = "listen";

inline const juce::StringArray toneNames { "LOW", "LOW MID", "HIGH MID", "HIGH" };
inline const juce::StringArray qualityNames { "NORMAL", "HIGH", "LOW LAT" };
inline const juce::StringArray stereoNames { "LINKED", "M/S", "L/R" };
inline constexpr float toneDefaultHz[4] { 120.0f, 400.0f, 2800.0f, 9000.0f };
inline constexpr float toneMinHz[4] { 40.0f, 150.0f, 1000.0f, 4000.0f };
inline constexpr float toneMaxHz[4] { 400.0f, 1200.0f, 6000.0f, 16000.0f };

inline juce::AudioProcessorValueTreeState::ParameterLayout layout()
{
    using namespace juce;
    using Attr = AudioParameterFloatAttributes;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto dbText = [] (float v, int) { v = std::round (v * 10.0f) / 10.0f + 0.0f; return String (v > 0.0f ? "+" : "") + String (v, 1) + " dB"; };
    auto pct = [] (float v, int) { return String (roundToInt (v)) + " %"; };
    auto hz = [] (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : String (roundToInt (v)) + " Hz"; };
    auto tone = [] (float v, int) { v = std::round (v * 10.0f) / 10.0f + 0.0f; return String (v > 0.0f ? "+" : "") + String (v, 1); };
    auto speed = [] (float v, int) { return v < 33 ? String ("FAST") : v < 67 ? String ("MEDIUM") : String ("SLOW"); };
    auto logRange = [] (float lo, float hi) { NormalisableRange<float> r (lo, hi, 0.0f); r.setSkewForCentre (std::sqrt (lo * hi)); return r; };

    // AMOUNT : la course basse (0-3) est plus fine, comme demandé pour les réglages subtils
    NormalisableRange<float> am (0.0f, 10.0f, 0.01f); am.setSkewForCentre (5.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { amount, 1 }, "Amount", am, 5.0f,
                                                        Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));
    for (int k = 0; k < 4; ++k)
    {
        NormalisableRange<float> tr (-10.0f, 10.0f, 0.01f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { toneLevel[k], 1 }, toneNames[k].toLowerCase().replace (" ", "-") + " level", tr, 0.0f,
                                                            Attr().withStringFromValueFunction (tone)));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { toneFreq[k], 1 }, toneNames[k].toLowerCase().replace (" ", "-") + " freq", logRange (toneMinHz[k], toneMaxHz[k]),
                                                            toneDefaultHz[k], Attr().withLabel ("Hz").withStringFromValueFunction (hz)));
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { toneOn[k], 1 }, toneNames[k].toLowerCase().replace (" ", "-") + " on", true));
    }
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { attack, 1 }, "Attack", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f,
                                                        Attr().withStringFromValueFunction (speed)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { release, 1 }, "Release", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f,
                                                        Attr().withStringFromValueFunction (speed)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { from, 1 }, "From", logRange (20.0f, 20000.0f), 20.0f,
                                                        Attr().withLabel ("Hz").withStringFromValueFunction (hz)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { to, 1 }, "To", logRange (20.0f, 20000.0f), 20000.0f,
                                                        Attr().withLabel ("Hz").withStringFromValueFunction (hz)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { squashCal, 1 }, "Squash Cal", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                                                        Attr().withLabel ("dB").withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { input, 1 }, "Input", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                                                        Attr().withLabel ("dB").withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { wetTrim, 1 }, "Wet Trim", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                                                        Attr().withLabel ("dB").withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { mix, 1 }, "Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f,
                                                        Attr().withLabel ("%").withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { output, 1 }, "Output", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
                                                        Attr().withLabel ("dB").withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { link, 1 }, "Stereo Link", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
                                                        Attr().withLabel ("%").withStringFromValueFunction (pct)));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { quality, 1 }, "Quality", qualityNames, 0,
                                                         AudioParameterChoiceAttributes().withAutomatable (false)));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { stereo, 1 }, "Stereo Mode", stereoNames, 0,
                                                         AudioParameterChoiceAttributes().withAutomatable (false)));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { delta, 1 }, "Delta", false));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { listen, 1 }, "Band Listen", StringArray { "OFF", "LOW", "LOW MID", "HIGH MID", "HIGH" }, 0,
                                                         AudioParameterChoiceAttributes().withAutomatable (false)));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { bypass, 1 }, "Bypass", false));
    return { p.begin(), p.end() };
}

/** Les réglages de session : un preset les laisse (la qualité aussi, pour ne pas changer la latence en parcourant). */
inline juce::StringArray notStored() { return { bypass, delta, quality, input, listen }; }
} // namespace params
