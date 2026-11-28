#pragma once

#include <array>
#include <cmath>
#include "Bands.h"

//==============================================================================
//  5/6. DYNAMIC COMPRESSION + SQUASH : la partie dépendante du niveau (AMOUNT au-dessus de 7).
//  Bande par bande, un seuil posé sur la FORME de la cible, à un niveau de référence (-34 dB par bande, soit environ
//  -18 LUFS de programme) décalé par SQUASH CAL :
//   - au-dessus du seuil : compression DESCENDANTE (jusqu'à 10:1 à AMOUNT 10) ;
//   - en dessous : compression ASCENDANTE (les détails remontent, jusqu'à +12 dB), jamais à plus de 36 dB sous le seuil
//     (le bruit de fond ne remonte pas).
//  Les seuils suivent l'oreille : plus bas et genou plus doux là où elle est sensible (2–5 kHz), plus hauts et genou
//  plus dur dans l'extrême grave et l'extrême aigu. Le son se rapproche de la forme visée, plus dense, plus soudé, avec
//  du grain, sans saturation. L'entrée en squash est progressive : sa part croît de 0 (AMOUNT 7) à 1 (AMOUNT 10).
//==============================================================================
namespace aether
{
class SquashEngine
{
public:
    /** fast : enveloppe rapide (dB) ; target, weight : la cible ; q : part de squash 0..1 ; calDb : SQUASH CAL */
    void compute (const std::array<float, kBands>& fast, const std::array<float, kBands>& slow, const std::array<float, kBands>& target,
                  const std::array<float, kBands>& weight, float q, float calDb) noexcept
    {
        meter = 0.0f;
        if (q <= 0.0f) { gain.fill (0.0f); return; }
        // la forme de la cible, à moyenne nulle
        double num = 0, den = 0;
        for (int b = 0; b < kBands; ++b) { num += (double) weight[(size_t) b] * target[(size_t) b]; den += weight[(size_t) b]; }
        const float mean = den > 0 ? (float) (num / den) : 0.0f;
        const float ratio = 1.0f + 5.0f * q, up = 1.0f + 2.5f * q;   // de la densité, pas un écrasement : la voix garde sa vie
        float top = -200.0f;
        for (auto v : slow) top = std::max (top, v);
        double mSum = 0, mW = 0;
        for (int b = 0; b < kBands; ++b)
        {
            const float ear = earDb (bandHz (b));                      // + : oreille sensible
            const float thr = (target[(size_t) b] - mean) - 34.0f - calDb - 0.8f * ear;
            const float knee = std::clamp (6.0f + 1.5f * ear, 3.0f, 12.0f);
            const float x = fast[(size_t) b] - thr;
            float g = 0.0f;
            if (x > -knee * 0.5f)   // descendante
            {
                const float over = x < knee * 0.5f ? (x + knee * 0.5f) * (x + knee * 0.5f) / (2.0f * knee) : x;
                g -= (1.0f - 1.0f / ratio) * over;
            }
            if (x < knee * 0.5f && x > -24.0f)   // ascendante, sauf dans le bruit de fond
            {
                const float under = x > -knee * 0.5f ? (knee * 0.5f - x) * (knee * 0.5f - x) / (2.0f * knee) : -x;
                g += std::min (9.0f, (1.0f - 1.0f / up) * under) * std::clamp ((x + 24.0f) / 8.0f, 0.0f, 1.0f)
                     * std::clamp ((slow[(size_t) b] - (top - 36.0f)) / 10.0f, 0.0f, 1.0f);   // jamais dans une bande presque vide
            }
            gain[(size_t) b] = q * std::clamp (g, -18.0f, 12.0f);
            mSum += (double) weight[(size_t) b] * std::abs (gain[(size_t) b]); mW += weight[(size_t) b];
        }
        meter = mW > 0 ? (float) (mSum / mW) : 0.0f;
        // lissage sur trois bandes : le squash suit des formes, pas des cases
        auto g0 = gain;
        for (int b = 0; b < kBands; ++b)
            gain[(size_t) b] = 0.25f * g0[(size_t) std::max (0, b - 1)] + 0.5f * g0[(size_t) b] + 0.25f * g0[(size_t) std::min (kBands - 1, b + 1)];
    }

    std::array<float, kBands> gain {};
    float meter = 0.0f;   // compression moyenne (dB), pour l'indicateur SQUASH
};
} // namespace aether
