#pragma once

#include <array>
#include <cmath>
#include "Bands.h"

//==============================================================================
//  4. FREQUENCY CORRECTION ENGINE : la partie indépendante du niveau (AMOUNT 0 à 7).
//  La correction suit le spectre « de ton » (la balance sur une syllabe ou deux), PAS chaque trame : les voyelles, les
//  formants, le niveau des syllabes continuent de bouger comme avant (c'est la vie de la voix). On compare cette
//  balance à la cible, toutes deux ramenées à la même hauteur moyenne (pondérée par l'oreille) :
//   - au-dessus de la cible : coupe (le carton, un médium qui s'accumule, un grave qui gonfle) ;
//   - en dessous : boost (un manque de corps, de présence, d'air) ;
//   - RÉSONANCES persistantes (spectre lent) : une bande qui dépasse nettement ses voisines est tenue en plus
//     (pièce, micro) ; les formants, larges et mobiles, ne le sont pas.
//  Une seule partie est rapide : au-dessus de 2,5 kHz, une crête soudaine (sifflante, dureté d'une attaque) est
//  tenue à l'ATTACK, d'autant plus qu'AMOUNT est haut ; elle n'est jamais boostée. Monter HIGH donne de l'air sans
//  sifflantes.
//  Gardes : rien à booster dans une bande presque vide (pas de souffle remonté), un trou énorme est une zone absente
//  (on n'y touche pas), sous 160 Hz boost plafonné, entre 2 et 5 kHz boost plafonné (présence sans dureté).
//  Puis recentrage (sonie), lissage entre bandes voisines, plafonds (-15 / +10 dB).
//==============================================================================
namespace aether
{
class CorrectionEngine
{
public:
    /** fast : enveloppe rapide ; tone : spectre de ton ; slow : spectre lent (dB) ; target, weight : de la cible ;
        amount01 : intensité 0..1 (AMOUNT 0..7) */
    void compute (const std::array<float, kBands>& fast, const std::array<float, kBands>& tone, const std::array<float, kBands>& slow,
                  const std::array<float, kBands>& target, const std::array<float, kBands>& toneOffset, const std::array<float, kBands>& weight,
                  float amount01, float polish = 0.0f) noexcept
    {
        double num = 0, den = 0;
        std::array<float, kBands> d {};
        for (int b = 0; b < kBands; ++b) { d[(size_t) b] = tone[(size_t) b] - (target[(size_t) b] - toneOffset[(size_t) b]); num += (double) weight[(size_t) b] * d[(size_t) b]; den += weight[(size_t) b]; }
        const float mean = den > 0 ? (float) (num / den) : 0.0f;
        float top = -200.0f;
        for (int b = 0; b < kBands; ++b) top = std::max (top, slow[(size_t) b]);
        // le bond du corps de la voix (150 Hz - 2 kHz) : au début d'une syllabe tout monte ensemble, ce n'est pas une sifflante
        double bn = 0; int bc = 0;
        for (int b = 0; b < kBands; ++b) if (bandHz (b) > 150.0f && bandHz (b) < 2000.0f) { bn += fast[(size_t) b] - tone[(size_t) b]; ++bc; }
        const float bodyJump = bc > 0 ? (float) (bn / bc) : 0.0f;
        const float A = amount01;
        std::array<float, kBands> g {}, hiss {};
        for (int b = 0; b < kBands; ++b)
        {
            const float hz = bandHz (b);
            const float dev = d[(size_t) b] - mean;
            float cut = dev > 0.75f ? -1.1f * (dev - 0.75f) : 0.0f;
            float boost = dev < -0.75f ? 0.75f * (-dev - 0.75f) : 0.0f;
            if (boost > 8.0f) boost = std::max (0.0f, 8.0f - (boost - 8.0f));   // un trou énorme : zone absente du son
            const float present = std::clamp ((slow[(size_t) b] - (top - 48.0f)) / 12.0f, 0.0f, 1.0f);
            // les QUATRE TONS agissent directement (leur forme, pas un EQ fixe : la correction autour reste adaptative)
            float tonePart = 0.9f * toneOffset[(size_t) b] * (toneOffset[(size_t) b] > 0.0f ? present : 1.0f);
            boost *= present;
            cut *= std::clamp ((slow[(size_t) b] - (top - 60.0f)) / 12.0f, 0.0f, 1.0f);
            if (hz < 160.0f) { boost = std::min (boost, 4.0f) * std::clamp ((slow[(size_t) b] - (top - 30.0f)) / 10.0f, 0.0f, 1.0f); cut *= 0.6f; }   // le fondamental et le corps : on ne les amincit pas
            if (hz > 2000.0f && hz < 5000.0f) boost = std::min (boost, 5.0f);
            if (hz > 6000.0f) cut *= 0.5f;   // l'air n'est pas coupé pour rien : seules les sifflantes et les résonances y sont tenues
            // résonance persistante : le spectre lent dépasse ses voisines (±2 bandes, une demi-octave) de plus de 3 dB
            const float l = slow[(size_t) std::max (0, b - 2)], r = slow[(size_t) std::min (kBands - 1, b + 2)];
            const float res = std::min (6.0f, std::max (0.0f, slow[(size_t) b] - 0.5f * (l + r) - 3.0f)) * present;
            // crête soudaine dans l'aigu : sifflante, dureté
            float sib = 0.0f, burst = 0.0f;
            if (hz > 2500.0f)
            {
                const float crest = (fast[(size_t) b] - tone[(size_t) b]) - std::max (0.0f, bodyJump);   // l'aigu bondit SEUL
                const float k = std::clamp ((crest - 6.0f) / 5.0f, 0.0f, 1.0f);
                burst = k;
                boost *= 1.0f - 0.4f * k;
                cut *= 1.0f - 0.85f * k;   // pendant un S, l'aigu monte : ce n'est pas un défaut de tonalité, on ne le coupe pas
                tonePart *= toneOffset[(size_t) b] > 0.0f ? 1.0f - 0.4f * k : 1.0f;
                sib = std::min (3.0f, 0.3f * std::max (0.0f, crest - 8.0f)) * present;   // juste le pic : le S reste un S
            }
            g[(size_t) b] = A * (cut + boost - 0.6f * res + tonePart);
            // le POLI qui monte avec AMOUNT (4 à 10) : moins de boue vers 280 Hz, du croustillant vers 5 kHz, de l'air au-dessus
            // de 8 kHz ; comme une voix prise dans un meilleur micro. Jamais sur une sifflante ni dans une bande vide.
            if (polish > 0.0f)
            {
                const float x = bandOct (b);
                auto gs = [x] (float c, float s) { return std::exp (-0.5f * (x - c) * (x - c) / (s * s)); };
                float pol = 2.5f / (1.0f + std::exp (-(x - 3.0f) / 0.35f)) - 1.5f * gs (-1.84f, 0.5f) + 0.8f * gs (2.32f, 0.4f);
                if (pol > 0.0f) pol *= present * (1.0f - 0.5f * burst);
                g[(size_t) b] += polish * pol;
            }
            hiss[(size_t) b] = std::min (1.0f, A) * sib;   // hors recentrage : une sifflante tenue ne remonte pas le reste
        }
        // sonie neutre : la correction est recentrée (70 %) sur sa moyenne pondérée par l'oreille et la présence
        double gn = 0, gd = 0;
        for (int b = 0; b < kBands; ++b) { gn += (double) weight[(size_t) b] * g[(size_t) b]; gd += weight[(size_t) b]; }
        const float gm = gd > 0 ? (float) (gn / gd) : 0.0f;
        for (int b = 0; b < kBands; ++b) g[(size_t) b] -= gm * std::clamp ((slow[(size_t) b] - (top - 48.0f)) / 12.0f, 0.0f, 1.0f);   // jamais dans le vide
        for (int b = 0; b < kBands; ++b) g[(size_t) b] -= hiss[(size_t) b];
        for (int b = 0; b < kBands; ++b)
        {
            auto at = [&g] (int i) { return g[(size_t) std::clamp (i, 0, kBands - 1)]; };
            gain[(size_t) b] = std::clamp (0.2f * at (b - 1) + 0.6f * at (b) + 0.2f * at (b + 1), -15.0f, 10.0f);
        }
    }

    std::array<float, kBands> gain {};
};
} // namespace aether
