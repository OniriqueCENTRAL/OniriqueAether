#pragma once

#include <array>
#include <cmath>
#include <vector>
#include "Bands.h"

//==============================================================================
//  2. SPECTRAL ANALYSIS : à chaque trame, l'énergie de chaque bande (à partir du spectre complexe de la FFT) et deux
//  enveloppes par bande :
//   - RAPIDE (F) : suit le signal avec l'ATTACK et le RELEASE de l'utilisateur (ce qui dépasse « maintenant ») ;
//   - LENTE (S)  : le caractère du son (~0,4 s à la montée, ~1,5 s à la descente) : la tendance que la cible respecte.
//  Les niveaux sont en dB, calés pour qu'un sinus à 0 dBFS lise ~0 dB dans sa bande.
//==============================================================================
namespace aether
{
class SpectralAnalysis
{
public:
    void prepare (double fs, int fftSize, int hop)
    {
        N = fftSize;
        binBand.assign ((size_t) N / 2 + 1, -1);
        for (int k = 1; k <= N / 2; ++k)
        {
            const double hz = (double) k * fs / N;
            int b = (int) std::floor ((double) kBands * std::log (hz / 20.0) / std::log (1000.0));
            binBand[(size_t) k] = (hz >= 20.0 && b >= 0 && b < kBands) ? b : -1;
        }
        // une bande sans case (extrême grave en petite FFT) prend la case la plus proche de son centre
        for (int b = 0; b < kBands; ++b)
        {
            bool has = false;
            for (int k = 1; k <= N / 2; ++k) has |= binBand[(size_t) k] == b;
            nearest[b] = has ? -1 : std::max (1, (int) std::lround (bandHz (b) * N / fs));
        }
        const double frameSec = (double) hop / fs;
        slowUp = (float) (1.0 - std::exp (-frameSec / 0.40));
        slowDown = (float) (1.0 - std::exp (-frameSec / 1.50));
        frameS = (float) frameSec;
        catchC = (float) (1.0 - std::exp (-frameSec / 0.04));
        // normalisation : fenêtre racine de Hann (somme ≈ N·2/π), puissance d'un sinus d'amplitude 1 ≈ (somme/2)²
        const double wsum = (double) N * 2.0 / 3.14159265358979;
        norm = (float) (4.0 / (wsum * wsum));
        reset();
    }

    void reset() noexcept { ref = -120.0f; silent = false; fast.fill (-120.0f); slow.fill (-120.0f); now.fill (-120.0f); tone.fill (-120.0f); }

    void setTimes (float attackMs, float releaseMs) noexcept
    {
        atk = 1.0f - std::exp (-frameS / std::max (0.001f, attackMs * 0.001f));
        rel = 1.0f - std::exp (-frameS / std::max (0.005f, releaseMs * 0.001f));
        // le spectre « de ton » : la balance sur une syllabe ou deux, pas trame par trame (la vie de la voix reste)
        toneC = 1.0f - std::exp (-frameS / (0.12f + 0.8f * releaseMs * 0.001f));
    }

    /** re, im : spectre (N/2+1 cases) d'une trame ; ajoute à `acc` (l'énergie des canaux est sommée avant analyse) */
    void accumulate (const float* re, const float* im, std::array<double, kBands>& acc) const noexcept
    {
        for (int k = 1; k <= N / 2; ++k)
        {
            const int b = binBand[(size_t) k];
            if (b >= 0) acc[(size_t) b] += (double) re[k] * re[k] + (double) im[k] * im[k];
        }
        for (int b = 0; b < kBands; ++b)
            if (nearest[b] > 0 && nearest[b] <= N / 2) acc[(size_t) b] += (double) re[nearest[b]] * re[nearest[b]] + (double) im[nearest[b]] * im[nearest[b]];
    }

    /** met à jour les enveloppes à partir des énergies de la trame (moyenne des canaux) */
    void update (const std::array<double, kBands>& power, double channels) noexcept
    {
        // SILENCE (pause du DAW, blanc entre deux phrases) : l'analyse est GELÉE. Sinon les enveloppes retomberaient
        // vers le silence et, à la reprise, toute la voix paraîtrait « trop forte » d'un coup (écrasée, puis rétablie).
        double tot = 0;
        for (int b = 0; b < kBands; ++b) tot += power[(size_t) b] / std::max (1.0, channels);
        const float lvl = 10.0f * std::log10 ((float) tot * norm + 1.0e-13f);
        ref = lvl > ref ? lvl : ref - frameS * 1.0f;            // la référence redescend de 1 dB par seconde
        silent = lvl < std::max (-80.0f, ref - 40.0f);
        if (silent) return;
        for (int b = 0; b < kBands; ++b)
        {
            const float db = 10.0f * std::log10 ((float) (power[(size_t) b] / std::max (1.0, channels)) * norm + 1.0e-13f);
            now[(size_t) b] = db;
            float& f = fast[(size_t) b];
            f += (db > f ? atk : rel) * (db - f);
            float& s = slow[(size_t) b];
            s += (db > s ? slowUp : slowDown) * (db - s);
            float& t = tone[(size_t) b];
            // une bande très en dessous du son du moment le rattrape vite (pas de faux « jaillissement »)
            t += (t < -119.0f ? 1.0f : (db - t > 12.0f ? std::max (toneC, catchC) : toneC)) * (db - t);
        }
    }

    void updatePower (const std::array<double, kBands>& power) noexcept { update (power, 1.0); }

    std::array<float, kBands> fast {}, slow {}, now {}, tone {};
    bool silent = false;   // trame de silence : rien n'a été mis à jour

private:
    int N = 1024;
    std::vector<int> binBand;
    int nearest[kBands] {};
    float atk = 0.3f, rel = 0.05f, toneC = 0.02f, slowUp = 0.01f, slowDown = 0.003f, frameS = 0.005f, norm = 1.0f, catchC = 0.1f, ref = -120.0f;
};
} // namespace aether
