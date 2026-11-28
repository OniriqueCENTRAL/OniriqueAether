#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"
#include "PresetList.h"
#include "ui/OniriquePresets.h"

//==============================================================================
//  Les presets d'usine d'ONIRIQUE AETHER : la liste est dans PresetList.h (partagée avec le banc).
//==============================================================================
namespace solopresets
{
inline juce::StringArray tagNames()
{
    juce::StringArray t;
    for (auto* n : aetherpresets::tagNames) t.add (n);
    return t;
}

inline std::vector<onirique::PresetBank::Stock> stockPresets()
{
    std::vector<onirique::PresetBank::Stock> out;
    for (const auto& d : aetherpresets::all())
    {
        onirique::PresetBank::Stock s { d.name, d.tags, {} };
        for (const auto& [id, v] : d.values) s.values.push_back ({ juce::String (id), v });
        out.push_back (std::move (s));
    }
    return out;
}
} // namespace solopresets
