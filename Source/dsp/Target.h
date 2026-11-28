#pragma once

#include <array>
#include <cmath>
#include "Bands.h"

//==============================================================================
//  3. ADAPTIVE TARGET ENGINE : vers quoi le son doit aller.
//   - La TENDANCE du signal : une pente (dB par octave) ajustée sur son spectre lent, pondérée par ce que l'oreille
//     entend, en deux passes robustes (les bosses et les creux pèsent moins que la tendance générale). C'est
//     l'équilibre « naturel » du son lui-même : les accumulations et les manques s'en écartent.
//   - Les QUATRE CONTRÔLES DE TON déplacent cette cible : LOW (plateau doux sous sa fréquence), LOW MID et HIGH MID
//     (bosses larges, ~1,5 octave), HIGH (plateau doux au-dessus). Chacun touche surtout sa zone mais un peu tout le
//     spectre. Leur somme est RECENTRÉE (moyenne pondérée nulle) : monter HIGH ne rend pas le son plus fort, il le
//     rééquilibre, en baissant un peu le reste. Les quatre agissent ensemble sans se contredire.
//  Valeur affichée -10..+10 (pas des dB) : fine autour de 0, ±12 dB d'écart de cible au bout.
//==============================================================================
namespace aether
{
struct ToneControl { float level = 0.0f, hz = 1000.0f; bool on = true; };

inline float toneDb (float v) noexcept { const float a = std::min (1.0f, std::abs (v) / 10.0f); return (v < 0 ? -1.0f : 1.0f) * 15.0f * std::pow (a, 1.3f); }

/** forme d'un contrôle de ton (0..1) en octaves x, autour de son centre c */
inline float toneShape (int which, float x, float c) noexcept
{
    switch (which)
    {
        case 0:  return 1.0f / (1.0f + std::exp ((x - c) / 0.45f));                   // LOW : plateau doux en dessous
        case 3:  return 1.0f / (1.0f + std::exp (-(x - c) / 0.45f));                  // HIGH : plateau doux au-dessus
        default: return std::exp (-0.5f * (x - c) * (x - c) / (0.65f * 0.65f));        // LOW MID, HIGH MID : bosses larges
    }
}

class TargetEngine
{
public:
    /** slow : spectre lent (dB) ; w : poids de la zone traitée (0..1) ; tones : les quatre contrôles */
    void compute (const std::array<float, kBands>& slow, const std::array<float, kBands>& w, const ToneControl* tones) noexcept
    {
        // poids : zone traitée × oreille × présence (une bande vide ne compte pas)
        float top = -200.0f;
        for (int b = 0; b < kBands; ++b) if (w[(size_t) b] > 0.0f) top = std::max (top, slow[(size_t) b]);
        std::array<float, kBands> wt {};
        for (int b = 0; b < kBands; ++b)
        {
            const float present = std::clamp ((slow[(size_t) b] - (top - 60.0f)) / 20.0f, 0.0f, 1.0f);
            wt[(size_t) b] = w[(size_t) b] * present * std::pow (10.0f, earDb (bandHz (b)) / 20.0f);
        }
        // pente robuste : moindres carrés pondérés, puis une seconde passe qui écarte les bandes très loin de la droite
        float a = 0, s = 0;
        fit (slow, wt, a, s);
        std::array<float, kBands> w2 = wt;
        for (int b = 0; b < kBands; ++b)
        {
            const float r = std::abs (slow[(size_t) b] - (a + s * bandOct (b)));
            w2[(size_t) b] *= r < 3.0f ? 1.0f : 3.0f / r;   // Huber
        }
        fit (slow, w2, a, s);
        slope = std::clamp (s, -9.0f, 3.0f);                 // un spectre musical ne monte pas vers l'aigu
        // les contrôles de ton, puis recentrage pondéré (neutre en sonie)
        std::array<float, kBands> off {};
        for (int k = 0; k < 4; ++k)
        {
            if (! tones[k].on || std::abs (tones[k].level) < 0.01f) continue;
            const float db = toneDb (tones[k].level), c = std::log2 (std::max (20.0f, tones[k].hz) / 1000.0f);
            for (int b = 0; b < kBands; ++b) off[(size_t) b] += db * toneShape (k, bandOct (b), c);
        }
        double num = 0, den = 0;
        for (int b = 0; b < kBands; ++b) { num += (double) wt[(size_t) b] * off[(size_t) b]; den += wt[(size_t) b]; }
        const float mean = den > 0 ? (float) (num / den) : 0.0f;
        // la FORME NATURELLE du son : son spectre lent lissé sur ~1,5 octave. Le corps d'une voix, ses grandes zones de
        // formants restent : ce sont elles qui font la voix. La cible n'en garde que la grande ligne, tirée en partie
        // (35 %, ±6 dB au plus) vers l'équilibre de la pente. Ce qui s'en écarte vraiment, ce sont les accumulations
        // étroites (le carton, une résonance de pièce ou de micro) et les trous.
        std::array<float, kBands> nat {};
        for (int b = 0; b < kBands; ++b)
        {
            double sn = 0, sd = 0;
            for (int j = std::max (0, b - 10); j <= std::min (kBands - 1, b + 10); ++j)
            {
                const double pres = std::clamp ((slow[(size_t) j] - (top - 60.0f)) / 20.0f, 0.0f, 1.0f) + 1e-4;
                const double k = std::exp (-0.5 * (j - b) * (j - b) / (3.4 * 3.4)) * pres;
                sn += k * slow[(size_t) j]; sd += k;
            }
            nat[(size_t) b] = (float) (sn / sd);
        }
        for (int b = 0; b < kBands; ++b)
        {
            toneOffset[(size_t) b] = off[(size_t) b] - mean;
            const float line = a + slope * bandOct (b);
            // une grande zone AU-DESSUS de l'équilibre (accumulation : carton, boue) est tirée plus fort qu'un creux
            const float pull = line < nat[(size_t) b] ? 0.55f : 0.35f;
            target[(size_t) b] = nat[(size_t) b] + pull * std::clamp (line - nat[(size_t) b], -7.0f, 6.0f) + toneOffset[(size_t) b];
            weight[(size_t) b] = wt[(size_t) b];
        }
    }

    std::array<float, kBands> target {}, toneOffset {}, weight {};
    float slope = -3.0f;

private:
    static void fit (const std::array<float, kBands>& y, const std::array<float, kBands>& w, float& a, float& s) noexcept
    {
        double sw = 0, sx = 0, sy = 0, sxx = 0, sxy = 0;
        for (int b = 0; b < kBands; ++b)
        {
            const double x = bandOct (b), ww = w[(size_t) b];
            sw += ww; sx += ww * x; sy += ww * y[(size_t) b]; sxx += ww * x * x; sxy += ww * x * y[(size_t) b];
        }
        if (sw < 1e-9) { a = -60.0f; s = -3.0f; return; }
        const double d = sw * sxx - sx * sx;
        s = std::abs (d) > 1e-9 ? (float) ((sw * sxy - sx * sy) / d) : -3.0f;
        a = (float) ((sy - s * sx) / sw);
    }
};
} // namespace aether
