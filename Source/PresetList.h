#pragma once

#include <utility>
#include <vector>

//==============================================================================
//  Les presets d'usine d'ONIRIQUE AETHER, en données simples (sans JUCE) : le plugin les lit (Presets.h) et le banc
//  les joue sur de vraies voix (Tests/AetherBench.cpp, « presets »). Un réglage non cité garde sa valeur d'usine
//  (AMOUNT 5, tons à 0 aux fréquences 120 / 400 / 2800 / 9000 Hz, ATTACK / RELEASE 40, tout le spectre, LINKED).
//
//  Repères : AMOUNT jusqu'à 7 = remodelage pur ; au-dessus = SQUASH (densité). Les tons vont de -10 à +10 (une cible,
//  pas des dB). ATTACK lent garde les attaques des consonnes ; RELEASE lent rend le mouvement plus calme.
//==============================================================================
namespace aetherpresets
{
enum Tags { vocals = 1, rap = 2, sung = 4, backing = 8, speech = 16, instruments = 32, bus = 64 };
inline const char* const tagNames[] { "Vocals", "Rap", "Sung", "Backing & Ad-libs", "Speech", "Instruments", "Bus & Master" };

struct Def
{
    const char* name;
    int tags;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<Def>& all()
{
    static const std::vector<Def> list {
        { "INIT", 0, {} },

        // ---- VOCALS : les bases, pour toutes les voix
        { "Vocal Presence", vocals, { { "amount", 6.0f }, { "lowMidLevel", -1.5f }, { "highMidLevel", 3.0f }, { "highLevel", 2.0f }, { "attack", 35 } } },
        { "Vocal Warmth", vocals, { { "amount", 6.0f }, { "lowLevel", 2.0f }, { "lowMidLevel", 2.5f }, { "highMidLevel", -1.0f }, { "highLevel", -0.5f } } },
        { "Air & Clarity", vocals, { { "amount", 6.5f }, { "lowMidLevel", -2.0f }, { "highMidLevel", 1.0f }, { "highLevel", 5.0f }, { "highFreq", 11000 } } },
        { "Smooth Brightness", vocals, { { "amount", 6.0f }, { "highMidLevel", -1.5f }, { "highLevel", 3.5f }, { "attack", 18 }, { "release", 50 } } },
        { "Dense Vocal", vocals, { { "amount", 8.6f }, { "lowMidLevel", 1.0f }, { "highMidLevel", 2.0f }, { "highLevel", 1.0f }, { "squashCal", 2.0f } } },
        { "Gentle Polish", vocals, { { "amount", 3.5f }, { "lowMidLevel", -1.0f }, { "highMidLevel", 1.0f }, { "highLevel", 1.5f }, { "release", 60 } } },
        { "Unbox the Voice", vocals, { { "amount", 6.5f }, { "lowMidLevel", -4.0f }, { "lowMidFreq", 480 }, { "highMidLevel", 1.0f }, { "attack", 30 } } },
        { "Mud Cleaner", vocals, { { "amount", 6.5f }, { "lowLevel", -1.5f }, { "lowMidLevel", -3.5f }, { "lowMidFreq", 260 }, { "from", 70 } } },
        { "Harsh Tamer", vocals, { { "amount", 6.5f }, { "highMidLevel", -3.5f }, { "highMidFreq", 3200 }, { "highLevel", 1.0f }, { "attack", 10 }, { "release", 35 } } },
        { "Silk Top", vocals, { { "amount", 6.0f }, { "highMidLevel", -1.0f }, { "highLevel", 4.0f }, { "highFreq", 12500 }, { "attack", 15 } } },
        { "Dark Mic Wake-Up", vocals, { { "amount", 7.0f }, { "lowMidLevel", -1.0f }, { "highMidLevel", 3.0f }, { "highLevel", 5.0f } } },
        { "Bright Mic Calm", vocals, { { "amount", 6.5f }, { "lowMidLevel", 1.0f }, { "highMidLevel", -2.0f }, { "highLevel", -3.0f }, { "attack", 15 } } },
        { "Thin Voice Filler", vocals, { { "amount", 6.5f }, { "lowLevel", 3.0f }, { "lowFreq", 160 }, { "lowMidLevel", 3.0f }, { "lowMidFreq", 350 }, { "release", 55 } } },
        { "Intimate & Close", vocals, { { "amount", 5.0f }, { "lowLevel", 2.0f }, { "lowFreq", 150 }, { "lowMidLevel", 1.0f }, { "highLevel", 2.0f }, { "release", 60 } } },
        { "Radio Forward", vocals, { { "amount", 8.4f }, { "lowMidLevel", -2.0f }, { "highMidLevel", 4.0f }, { "highLevel", 1.0f }, { "squashCal", 1.0f } } },
        { "Parallel Thickener", vocals, { { "amount", 9.2f }, { "lowMidLevel", 2.0f }, { "highMidLevel", 1.0f }, { "squashCal", 3.0f }, { "mix", 45 } } },

        // ---- RAP
        { "Rap Lead Punch", vocals | rap, { { "amount", 8.0f }, { "lowLevel", 1.0f }, { "lowMidLevel", -2.5f }, { "highMidLevel", 3.5f }, { "attack", 62 }, { "release", 25 } } },
        { "Rap Upfront", vocals | rap, { { "amount", 8.8f }, { "lowMidLevel", -1.0f }, { "highMidLevel", 3.0f }, { "highLevel", 2.0f }, { "squashCal", 2.0f } } },
        { "Trap Air", vocals | rap, { { "amount", 7.0f }, { "lowMidLevel", -2.0f }, { "highMidLevel", 1.0f }, { "highLevel", 6.0f }, { "highFreq", 12000 }, { "attack", 25 } } },
        { "Drill Grit", vocals | rap, { { "amount", 9.5f }, { "lowMidLevel", 1.0f }, { "highMidLevel", 4.0f }, { "highMidFreq", 2400 }, { "squashCal", 2.0f }, { "attack", 55 } } },
        { "Boom Bap Warmth", vocals | rap, { { "amount", 6.5f }, { "lowLevel", 2.0f }, { "lowMidLevel", 2.0f }, { "lowMidFreq", 320 }, { "highLevel", -2.0f } } },
        { "Melodic Rap Glow", vocals | rap | sung, { { "amount", 6.5f }, { "lowMidLevel", -1.0f }, { "highMidLevel", 2.0f }, { "highLevel", 3.0f }, { "release", 55 } } },
        { "Fast Flow Clarity", vocals | rap, { { "amount", 7.0f }, { "lowLevel", -1.0f }, { "lowMidLevel", -3.0f }, { "highMidLevel", 3.0f }, { "highMidFreq", 3400 }, { "attack", 70 }, { "release", 15 } } },

        // ---- SUNG
        { "Pop Lead Sheen", vocals | sung, { { "amount", 7.0f }, { "lowMidLevel", -1.5f }, { "highMidLevel", 2.0f }, { "highLevel", 4.0f } } },
        { "R&B Silk", vocals | sung, { { "amount", 6.5f }, { "lowLevel", 1.5f }, { "highMidLevel", -1.0f }, { "highLevel", 3.0f }, { "attack", 20 }, { "release", 60 } } },
        { "Ballad Warmth", vocals | sung, { { "amount", 5.0f }, { "lowLevel", 2.0f }, { "lowMidLevel", 1.5f }, { "highLevel", 1.0f }, { "release", 70 } } },
        { "Belt Control", vocals | sung, { { "amount", 8.3f }, { "highMidLevel", -2.5f }, { "highMidFreq", 2500 }, { "highLevel", 1.0f }, { "attack", 10 }, { "squashCal", -2.0f } } },
        { "Soft Falsetto Lift", vocals | sung, { { "amount", 6.0f }, { "lowLevel", 2.0f }, { "lowFreq", 180 }, { "highLevel", 3.0f }, { "release", 60 } } },
        { "Rock Vocal Edge", vocals | sung, { { "amount", 8.5f }, { "lowMidLevel", -1.0f }, { "highMidLevel", 4.5f }, { "highMidFreq", 2200 }, { "attack", 45 } } },
        { "Classical Natural", vocals | sung, { { "amount", 3.5f }, { "lowMidLevel", -1.0f }, { "highLevel", 1.5f }, { "attack", 60 }, { "release", 80 } } },
        { "Soul Body", vocals | sung, { { "amount", 6.0f }, { "lowLevel", 1.0f }, { "lowMidLevel", 3.0f }, { "lowMidFreq", 550 }, { "highMidLevel", 1.0f }, { "highLevel", -1.0f } } },

        // ---- BACKING & AD-LIBS
        { "Backing Tuck", vocals | backing, { { "amount", 7.0f }, { "lowLevel", -3.0f }, { "lowMidLevel", -2.0f }, { "highLevel", 3.0f } } },
        { "Stack Blend", vocals | backing, { { "amount", 8.6f }, { "highMidLevel", -1.0f }, { "highLevel", 2.0f }, { "squashCal", 2.0f }, { "release", 60 } } },
        { "Wide Stack Air", vocals | backing, { { "amount", 6.5f }, { "stereo", 1 }, { "link", 20 }, { "lowLevel", -2.0f }, { "highLevel", 4.0f } } },
        { "Ad-libs Forward", vocals | backing | rap, { { "amount", 8.0f }, { "lowLevel", -2.0f }, { "lowMidLevel", -1.5f }, { "highMidLevel", 4.0f }, { "attack", 50 } } },
        { "Harmony Pad", vocals | backing, { { "amount", 6.0f }, { "highMidLevel", -2.0f }, { "highLevel", 2.0f }, { "attack", 45 }, { "release", 80 } } },
        { "Double Smoother", vocals | backing, { { "amount", 7.5f }, { "highMidLevel", -3.0f }, { "highMidFreq", 3600 }, { "highLevel", -1.0f }, { "attack", 8 } } },

        // ---- SPEECH : podcast, voix off, stream
        { "Podcast Clear", vocals | speech, { { "amount", 7.0f }, { "lowLevel", 1.0f }, { "lowMidLevel", -2.5f }, { "highMidLevel", 2.0f }, { "from", 70 } } },
        { "Voice-Over Broadcast", vocals | speech, { { "amount", 8.8f }, { "lowLevel", 2.5f }, { "lowFreq", 140 }, { "highMidLevel", 2.0f }, { "squashCal", 2.0f } } },
        { "Home Recording Rescue", vocals | speech, { { "amount", 7.5f }, { "lowMidLevel", -3.5f }, { "lowMidFreq", 350 }, { "highMidLevel", 2.0f }, { "highLevel", 2.0f } } },
        { "Cheap Mic Upgrade", vocals | speech, { { "amount", 7.0f }, { "lowLevel", 3.0f }, { "lowMidLevel", -2.0f }, { "highMidLevel", -1.0f }, { "highLevel", 3.0f } } },

        // ---- INSTRUMENTS
        { "Drum Punch", instruments, { { "amount", 8.2f }, { "lowLevel", 2.0f }, { "lowMidLevel", -2.5f }, { "highMidLevel", 2.0f }, { "attack", 72 }, { "release", 18 } } },
        { "Bass Weight", instruments, { { "amount", 6.0f }, { "lowLevel", 4.0f }, { "lowMidLevel", -1.5f }, { "highMidLevel", 1.0f }, { "lowFreq", 80 }, { "from", 25 }, { "to", 6000 } } },
        { "Guitar Clarity", instruments, { { "amount", 6.0f }, { "lowLevel", -2.0f }, { "lowMidLevel", -2.0f }, { "highMidLevel", 2.5f }, { "highLevel", 1.0f }, { "from", 80 } } },
        { "Piano Warmth", instruments, { { "amount", 5.5f }, { "lowLevel", 1.5f }, { "lowMidLevel", 2.0f }, { "highMidLevel", -1.0f }, { "highLevel", -1.0f }, { "release", 60 } } },
        { "Synth Shine", instruments, { { "amount", 6.5f }, { "lowMidLevel", -1.0f }, { "highMidLevel", 1.0f }, { "highLevel", 4.0f } } },
        { "Beat Brightener", instruments | bus, { { "amount", 5.5f }, { "lowMidLevel", -1.5f }, { "highLevel", 3.0f }, { "release", 55 } } },

        // ---- BUS & MASTER
        { "Mix Bus Sheen", bus, { { "amount", 4.5f }, { "highMidLevel", 1.0f }, { "highLevel", 2.5f }, { "release", 60 } } },
        { "Gentle Glue", bus, { { "amount", 7.8f }, { "squashCal", -2.0f }, { "attack", 50 }, { "release", 60 } } },
        { "Analog Warmth", bus, { { "amount", 5.0f }, { "lowLevel", 2.0f }, { "lowMidLevel", 1.5f }, { "highLevel", -1.5f } } },
        { "Wide & Clear", bus, { { "amount", 5.5f }, { "stereo", 1 }, { "link", 30 }, { "lowMidLevel", -2.0f }, { "highMidLevel", 1.5f }, { "highLevel", 2.5f } } },
        { "Master Polish", bus, { { "amount", 4.0f }, { "lowMidLevel", -1.0f }, { "highMidLevel", 0.5f }, { "highLevel", 1.5f }, { "attack", 50 }, { "release", 70 } } },
        { "Vocal Bus Glue", bus | vocals, { { "amount", 7.8f }, { "lowMidLevel", -1.0f }, { "highLevel", 1.5f }, { "squashCal", -1.0f }, { "release", 55 } } },
    };
    return list;
}
} // namespace aetherpresets
