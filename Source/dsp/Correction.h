#pragma once

#include <array>
#include <cmath>
#include "Bands.h"

//==============================================================================
//  4. FREQUENCY CORRECTION ENGINE : la partie indépendante du niveau (AMOUNT 0 à 7).
//  On compare la forme du son « maintenant » (enveloppe rapide) à la cible, toutes deux ramenées à la même hauteur
//  moyenne (pondérée par l'oreille) : seul l'écart de FORME compte, jamais le volume. Puis, bande par bande :
//   - au-dessus de la cible : coupe (une accumulation, un médium qui ressort, un grave qui gonfle) ;
//   - en dessous : boost (un manque de corps, de présence, d'air) ;
//   - RÉSONANCES : une bande qui dépasse nettement ses voisines est tenue en plus (les irrégularités d'un son brut).
//  Gardes (le traitement ne s'applique jamais aveuglément) :
//   - pas de boost dans une bande presque vide (pas de souffle remonté) ;
//   - au-dessus de 3 kHz, une crête rapide (sifflante, attaque) n'est pas boostée et se voit coupée un peu plus :
//     monter HIGH donne de la brillance sans sifflantes ;
//   - sous 160 Hz, le boost est plafonné et la coupe plus prompte : du poids sans grave gonflé ;
//   - entre 2 et 5 kHz (là où l'oreille est la plus sensible), le boost est plafonné : de la présence sans dureté.
//  Puis lissage entre bandes voisines, plafonds (-15 / +10 dB) ; le lissage dans le temps se fait après le squash.
//==============================================================================
namespace aether
{
class CorrectionEngine
{
public:
    /** fast, slow : enveloppes (dB) ; target, weight : de la cible ; amount01 : intensité 0..1 (AMOUNT 0..7) */
    void compute (const std::array<float, kBands>& fast, const std::array<float, kBands>& slow,
                  const std::array<float, kBands>& target, const std::array<float, kBands>& weight, float amount01) noexcept
    {
        // l'écart de forme, ramené à une moyenne nulle
        double num = 0, den = 0;
        std::array<float, kBands> d {};
        for (int b = 0; b < kBands; ++b) { d[(size_t) b] = fast[(size_t) b] - target[(size_t) b]; num += (double) weight[(size_t) b] * d[(size_t) b]; den += weight[(size_t) b]; }
        const float mean = den > 0 ? (float) (num / den) : 0.0f;
        float top = -200.0f;
        for (int b = 0; b < kBands; ++b) top = std::max (top, slow[(size_t) b]);
        const float A = amount01;
        std::array<float, kBands> g {};
        for (int b = 0; b < kBands; ++b)
        {
            const float hz = bandHz (b);
            const float dev = d[(size_t) b] - mean;
            float cut = dev > 0.75f ? -(dev - 0.75f) : 0.0f;
            float boost = dev < -0.75f ? (-dev - 0.75f) : 0.0f;
            // un manque modéré est un manque de ton ; un très grand écart, c'est une zone absente du son : on n'y touche pas
            if (boost > 10.0f) boost = std::max (0.0f, 10.0f - (boost - 10.0f));
            // présence de la bande : rien à booster ni à couper dans le vide
            const float present = std::clamp ((slow[(size_t) b] - (top - 48.0f)) / 12.0f, 0.0f, 1.0f);
            boost *= present;
            cut *= std::clamp ((slow[(size_t) b] - (top - 60.0f)) / 12.0f, 0.0f, 1.0f);
            // crête rapide dans l'aigu : sifflante ou attaque
            if (hz > 3000.0f)
            {
                const float crest = fast[(size_t) b] - slow[(size_t) b];
                const float k = std::clamp ((crest - 2.5f) / 4.0f, 0.0f, 1.0f);
                boost *= 1.0f - k;
                cut *= 1.0f + 0.6f * k;
            }
            if (hz < 160.0f) { boost = std::min (boost, 4.0f) * std::clamp ((slow[(size_t) b] - (top - 30.0f)) / 10.0f, 0.0f, 1.0f); cut *= 1.2f; }
            if (hz > 2000.0f && hz < 5000.0f) boost = std::min (boost, 5.0f);
            // résonance : la bande dépasse ses voisines (±2) de plus de 2 dB
            const float l = fast[(size_t) std::max (0, b - 2)], r = fast[(size_t) std::min (kBands - 1, b + 2)];
            const float res = std::min (10.0f, std::max (0.0f, fast[(size_t) b] - 0.5f * (l + r) - 2.0f)) * present;
            g[(size_t) b] = A * (cut + boost - 0.5f * res);
        }
        // sonie neutre : la correction est recentrée (70 %) sur sa moyenne pondérée par l'oreille et la présence
        double gn = 0, gd = 0;
        for (int b = 0; b < kBands; ++b) { gn += (double) weight[(size_t) b] * g[(size_t) b]; gd += weight[(size_t) b]; }
        const float gm = gd > 0 ? 0.7f * (float) (gn / gd) : 0.0f;
        for (int b = 0; b < kBands; ++b) g[(size_t) b] -= gm * std::clamp ((slow[(size_t) b] - (top - 48.0f)) / 12.0f, 0.0f, 1.0f);   // jamais dans le vide
        for (int b = 0; b < kBands; ++b)
        {
            auto at = [&g] (int i) { return g[(size_t) std::clamp (i, 0, kBands - 1)]; };
            gain[(size_t) b] = std::clamp (0.2f * at (b - 1) + 0.6f * at (b) + 0.2f * at (b + 1), -15.0f, 10.0f);
        }
    }

    std::array<float, kBands> gain {};
};
} // namespace aether
