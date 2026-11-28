#pragma once

#include <array>
#include <cmath>
#include "Bands.h"

//==============================================================================
//  5/6. DYNAMIC COMPRESSION + SQUASH (AMOUNT au-dessus de 7) : de la DENSITÉ et du DÉTAIL, jamais un écrasement.
//  Le squash ne regarde pas le niveau absolu (une voix forte ou faible dans le DAW est traitée pareil) : chaque bande
//  est comparée à SON PROPRE niveau du moment (le spectre de ton, une syllabe ou deux). Ainsi le niveau des syllabes,
//  les nuances, le relief d'une phrase restent ; seul ce qui dépasse localement dans une bande est tenu :
//   - DESCENDANT : une bande qui jaillit au-dessus de son niveau (une voyelle qui sonne dur, un médium qui gonfle
//     sur une note, une résonance qui s'allume) est tenue, en douceur (genou de 6 dB, jusqu'à 3:1 à AMOUNT 10).
//     L'ATTACK du plugin laisse passer les attaques des consonnes : le son reste croustillant.
//   - ASCENDANT : les détails d'une bande juste sous son niveau (la fin d'un mot, le grain, le souffle de la voix)
//     remontent un peu (+4 dB au plus), jamais dans le silence ni dans une bande presque vide.
//  Les seuils suivent l'oreille : plus bas là où elle est sensible (2–5 kHz, la dureté), plus hauts dans le grave.
//  SQUASH CAL : la sensibilité (plus haut, il tient plus tôt). L'entrée est progressive de 7 à 10.
//==============================================================================
namespace aether
{
class SquashEngine
{
public:
    /** fast : enveloppe rapide ; tone : niveau du moment ; slow : spectre lent (dB) ; weight : poids de la cible ;
        q : part de squash 0..1 ; calDb : SQUASH CAL */
    void compute (const std::array<float, kBands>& fast, const std::array<float, kBands>& tone, const std::array<float, kBands>& slow,
                  const std::array<float, kBands>& weight, float q, float calDb) noexcept
    {
        meter = 0.0f;
        if (q <= 0.0f) { gain.fill (0.0f); return; }
        const float ratio = 1.0f + 3.0f * q;
        float top = -200.0f;
        for (auto v : slow) top = std::max (top, v);
        // le bond de toute la voix à cet instant (une syllabe qui monte en entier) : on ne le compresse PAS
        double jn = 0, jd = 0;
        for (int b = 0; b < kBands; ++b)
        {
            const double pr = std::clamp ((slow[(size_t) b] - (top - 30.0f)) / 10.0f, 0.0f, 1.0f) * weight[(size_t) b];
            jn += pr * (fast[(size_t) b] - tone[(size_t) b]); jd += pr;
        }
        const float jump = jd > 0 ? (float) (jn / jd) : 0.0f;
        double mSum = 0, mW = 0;
        for (int b = 0; b < kBands; ++b)
        {
            const float hz = bandHz (b);
            const float ear = earDb (hz);                                   // + : oreille sensible
            const float present = std::clamp ((slow[(size_t) b] - (top - 40.0f)) / 10.0f, 0.0f, 1.0f);
            const float x = (fast[(size_t) b] - tone[(size_t) b]) - jump;   // ce qui ressort par rapport au reste de la voix
            const float thr = std::clamp (1.5f - 0.15f * calDb - 0.4f * ear + (hz < 200.0f ? 1.5f : 0.0f), -2.0f, 8.0f);
            constexpr float knee = 6.0f;
            float g = 0.0f;
            const float o = x - thr;
            if (o > -knee * 0.5f)
            {
                const float over = o < knee * 0.5f ? (o + knee * 0.5f) * (o + knee * 0.5f) / (2.0f * knee) : o;
                g -= (1.0f - 1.0f / ratio) * over;
            }
            // les détails juste sous le niveau du moment (pas le silence : au plus 15 dB dessous)
            if (x < -2.0f && x > -15.0f)
                g += q * std::min (4.0f, 0.3f * (-2.0f - x)) * std::clamp ((x + 15.0f) / 5.0f, 0.0f, 1.0f);
            if (hz > 4000.0f) g = std::max (g, -1.0f);   // les S sont déjà tenus par la correction : le squash ne les écrase pas en plus
            gain[(size_t) b] = std::clamp (g, -9.0f, 4.0f) * present;
            mSum += (double) weight[(size_t) b] * std::abs (gain[(size_t) b]); mW += weight[(size_t) b];
        }
        meter = mW > 0 ? (float) (mSum / mW) : 0.0f;
        auto g0 = gain;
        for (int b = 0; b < kBands; ++b)
            gain[(size_t) b] = 0.25f * g0[(size_t) std::max (0, b - 1)] + 0.5f * g0[(size_t) b] + 0.25f * g0[(size_t) std::min (kBands - 1, b + 1)];
    }

    std::array<float, kBands> gain {};
    float meter = 0.0f;   // compression moyenne (dB), pour l'indicateur SQUASH
};
} // namespace aether
