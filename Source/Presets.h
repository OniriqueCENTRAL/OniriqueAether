#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "ui/OniriquePresets.h"

//==============================================================================
//  Les presets d'usine d'ONIRIQUE AETHER : de vrais réglages du moteur (AMOUNT, cible tonale, vitesses, zone, stéréo).
//  Un réglage non cité reprend sa valeur d'usine (AMOUNT 5, tons à 0, ATTACK / RELEASE 40, tout le spectre).
//==============================================================================
namespace solopresets
{
enum Tags { vocals = 1, instruments = 2, bus = 4 };

inline juce::StringArray tagNames() { return { "Vocals", "Instruments", "Bus & Master" }; }

inline std::vector<onirique::PresetBank::Stock> stockPresets()
{
    using namespace params;
    const auto& L = toneLevel; const auto& F = toneFreq;
    return {
        { "INIT", 0, {} },
        // VOCALS
        { "Vocal Presence", vocals, { { amount, 6.0f }, { L[1], -1.5f }, { L[2], 3.0f }, { L[3], 2.0f }, { attack, 35 } } },
        { "Vocal Warmth", vocals, { { amount, 6.0f }, { L[0], 2.0f }, { L[1], 2.5f }, { L[2], -1.0f }, { L[3], -0.5f } } },
        { "Air & Clarity", vocals, { { amount, 6.5f }, { L[1], -2.0f }, { L[2], 1.0f }, { L[3], 5.0f }, { F[3], 11000 } } },
        { "Smooth Brightness", vocals, { { amount, 6.0f }, { L[2], -1.5f }, { L[3], 3.5f }, { attack, 18 }, { release, 50 } } },
        { "Dense Vocal", vocals, { { amount, 8.6f }, { L[1], 1.0f }, { L[2], 2.0f }, { L[3], 1.0f }, { squashCal, 2.0f } } },
        // INSTRUMENTS
        { "Drum Punch", instruments, { { amount, 8.2f }, { L[0], 2.0f }, { L[1], -2.5f }, { L[2], 2.0f }, { attack, 72 }, { release, 18 } } },
        { "Bass Weight", instruments, { { amount, 6.0f }, { L[0], 4.0f }, { L[1], -1.5f }, { L[2], 1.0f }, { F[0], 80 }, { from, 25 }, { to, 6000 } } },
        { "Guitar Clarity", instruments, { { amount, 6.0f }, { L[0], -2.0f }, { L[1], -2.0f }, { L[2], 2.5f }, { L[3], 1.0f }, { from, 80 } } },
        { "Piano Warmth", instruments, { { amount, 5.5f }, { L[0], 1.5f }, { L[1], 2.0f }, { L[2], -1.0f }, { L[3], -1.0f }, { release, 60 } } },
        { "Synth Shine", instruments, { { amount, 6.5f }, { L[1], -1.0f }, { L[2], 1.0f }, { L[3], 4.0f } } },
        // BUS & MASTER
        { "Mix Bus Sheen", bus, { { amount, 4.5f }, { L[2], 1.0f }, { L[3], 2.5f }, { release, 60 } } },
        { "Gentle Glue", bus, { { amount, 7.8f }, { squashCal, -2.0f }, { attack, 50 }, { release, 60 } } },
        { "Analog Warmth", bus, { { amount, 5.0f }, { L[0], 2.0f }, { L[1], 1.5f }, { L[3], -1.5f } } },
        { "Wide & Clear", bus, { { amount, 5.5f }, { stereo, 1 }, { link, 30 }, { L[1], -2.0f }, { L[2], 1.5f }, { L[3], 2.5f } } },
        { "Master Polish", bus, { { amount, 4.0f }, { L[1], -1.0f }, { L[2], 0.5f }, { L[3], 1.5f }, { attack, 50 }, { release, 70 } } },
    };
}
} // namespace solopresets
