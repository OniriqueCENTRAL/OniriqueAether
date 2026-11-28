#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>
#include "Bands.h"
#include "Analysis.h"
#include "Target.h"
#include "Correction.h"
#include "Squash.h"
#include "MinPhaseEq.h"
#include "Common.h"

//==============================================================================
//  ONIRIQUE AETHER : le moteur (voir ARCHITECTURE.md). Il relie les modules :
//   1. Input Analysis      gain d'entrée, routage stéréo (LINKED, M/S, L/R, mono), niveaux pour les calibrages
//   2. Spectral Analysis   (Analysis.h) sur chaque trame STFT
//   3. Adaptive Target     (Target.h)
//   4. Frequency Correction(Correction.h)
//   5/6. Dynamic + Squash  (Squash.h)
//   filtrage               STFT à recouvrement 75 % (NORMAL, HIGH) ou cloches à phase minimale (LOW LATENCY)
//   7. Output Stage        WET TRIM, MIX en phase, DELTA, OUTPUT, BYPASS en fondu
//  Tout est alloué dans prepare() ; le fil audio n'alloue rien et ne verrouille rien.
//==============================================================================
namespace aether
{
using onirique::dbToGain; using onirique::sanitize;
}
namespace aether
{
enum Quality { normal = 0, high = 1, lowLatency = 2 };
enum StereoMode { linked = 0, midSide = 1, leftRight = 2 };

struct Settings
{
    float amount = 5.0f;                    // 0..10 (au-dessus de 7 : SQUASH)
    ToneControl tones[4] { { 0, 120, true }, { 0, 400, true }, { 0, 2800, true }, { 0, 9000, true } };
    float attack = 40.0f, release = 40.0f;   // 0 rapide .. 100 lent
    float from = 20.0f, to = 20000.0f;
    float squashCal = 0.0f, inputDb = 0.0f, wetTrimDb = 0.0f, mix = 1.0f, outputDb = 0.0f, link = 0.5f;
    int stereo = linked;
    int listen = -1;                         // écoute de la zone d'un contrôle de ton (0..3), -1 : non
    bool delta = false, bypass = false;
};

/** Ce que l'écran montre (écrit par le fil audio, lu par l'interface, sans verrou). */
struct Display
{
    std::array<std::atomic<float>, kBands> input, target, gain, tone, squash;
    std::atomic<float> squashMeter { 0.0f }, inLevel { -100.0f }, outLevel { -100.0f };
    std::atomic<int> sequence { 0 };
    Display() { for (int i = 0; i < kBands; ++i) { input[(size_t) i] = -100.0f; target[(size_t) i] = -100.0f; gain[(size_t) i] = 0.0f; tone[(size_t) i] = 0.0f; squash[(size_t) i] = 0.0f; } }
};

class Engine
{
public:
    void prepare (double sampleRate, int quality, int numChannels)
    {
        fs = sampleRate;
        q = juce::jlimit (0, 2, quality);
        nch = juce::jlimit (1, 2, numChannels);
        const int base = fs <= 50000.0 ? 1 : (fs <= 100000.0 ? 2 : 4);
        N = (q == high ? 2048 : 1024) * base;
        hop = N / 4;
        order = 0; while ((1 << order) < N) ++order;
        fft = std::make_unique<juce::dsp::FFT> (order);
        latency = q == lowLatency ? 0 : N;
        win.assign ((size_t) N, 0.0f);
        for (int i = 0; i < N; ++i) win[(size_t) i] = std::sqrt (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) N));   // racine de Hann périodique
        for (int c = 0; c < 2; ++c)
        {
            inBuf[c].assign ((size_t) N, 0.0f);
            ola[c].assign ((size_t) N, 0.0f);
            outHop[c].assign ((size_t) hop, 0.0f);
            work[c].assign ((size_t) (2 * N), 0.0f);
            dry[c].assign ((size_t) (N + 8), 0.0f);
            analysis[c].prepare (fs, N, hop);
            gainS[c].fill (0.0f); makeup[c] = 0.0f;
            eq[c].prepare (fs);
        }
        for (auto& v : binsIn) v = 0;
        for (int k = 1; k <= N / 2; ++k) { const int b = binBand (k); if (b >= 0) ++binsIn[b]; }
        for (auto& v : psd) v.assign ((size_t) N / 2 + 1, 0.0);
        binPos.assign ((size_t) N / 2 + 1, 0.0f);
        for (int k = 0; k <= N / 2; ++k) binPos[(size_t) k] = juce::jlimit (0.0f, (float) (kBands - 1), bandPos ((float) k * (float) fs / (float) N));
        pos = N - hop; dryPos = 0;
        frameSec = (float) hop / (float) fs;
        smoothA = (float) (1.0 - std::exp (-1.0 / (0.03 * fs)));
        lvlA = (float) (1.0 - std::exp (-1.0 / (3.0 * fs)));
        dEnvA = (float) (1.0 - std::exp (-1.0 / (0.010 * fs)));
        dRefA = (float) (1.0 - std::exp (-1.0 / (1.5 * fs)));
        dAtk = (float) (1.0 - std::exp (-1.0 / (0.004 * fs)));
        dRel = (float) (1.0 - std::exp (-1.0 / (0.180 * fs)));
        dLpA = (float) (1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 2500.0 / fs)); dLp = 0.0f; dBody[0] = dBody[1] = 0.0f;
        dEnv = dRef = 0.0; dGr = 0.0f; dDc[0] = dDc[1] = 0.0f; densS = 0.0f;
        inMs = wetMs = 1.0e-8;
        mixS = 1.0f; outS = 1.0f; byS = 0.0f; deltaS = 0.0f; trimS = 1.0f; inS = 1.0f;
        first = true;
    }

    int getLatency() const noexcept { return latency; }
    int getQuality() const noexcept { return q; }

    void process (juce::AudioBuffer<float>& buf, const Settings& s, Display& disp)
    {
        settings = s;
        const int n = buf.getNumSamples();
        const int chans = std::min (nch, buf.getNumChannels());
        if (n <= 0 || chans <= 0) return;
        float* L = buf.getWritePointer (0);
        float* R = chans > 1 ? buf.getWritePointer (1) : nullptr;
        const bool stereoIn = R != nullptr;
        const int mode = stereoIn ? s.stereo : linked;
        const int groups = (stereoIn && mode != linked) ? 2 : 1;   // analyses séparées (M/S, L/R) ou une seule

        for (int c = 0; c < 2; ++c) analysis[c].setTimes (attackMs (s.attack), releaseMs (s.release));
        const float inT = dbToGain (s.inputDb), trimT = dbToGain (s.wetTrimDb), outT = dbToGain (s.outputDb);
        // DENSITÉ (AMOUNT 6 à 10) : une compression très transparente et quelques harmoniques, à la place d'un écrasement
        const float densT = juce::jlimit (0.0f, 1.0f, (s.amount - 6.0f) / 4.0f);
        const float mixT = juce::jlimit (0.0f, 1.0f, s.mix), byT = s.bypass ? 1.0f : 0.0f, deltaT = s.delta ? 1.0f : 0.0f;
        if (first) { inS = inT; trimS = trimT; outS = outT; mixS = mixT; byS = byT; deltaS = deltaT; first = false; }
        // écoute de bande : le son traité, réduit à la zone que le contrôle de ton touche le plus (passe-bas pour LOW,
        // passe-haut pour HIGH, passe-bande pour les médiums), deux étages
        const int lis = s.listen >= 0 && s.listen < 4 ? s.listen : -1;
        const float lisHz = lis >= 0 ? s.tones[lis].hz : 0.0f;
        if (lis != listenNow || std::abs (lisHz - listenHz) > 0.5f)
        {
            listenNow = lis; listenHz = lisHz;
            if (lis >= 0)
            {
                const double f = juce::jlimit (30.0, fs * 0.45, (double) lisHz);
                const auto c = lis == 0 ? onirique::BiquadCoeffs::lowpass (fs, std::min (fs * 0.45, f * 1.6), 0.707)
                             : lis == 3 ? onirique::BiquadCoeffs::highpass (fs, f / 1.6, 0.707)
                                        : onirique::BiquadCoeffs::bandpass (fs, f, 0.9);
                for (auto& b : lisF) b.setCoeffs (c);
            }
        }

        for (int i = 0; i < n; ++i)
        {
            inS += smoothA * (inT - inS); trimS += smoothA * (trimT - trimS); outS += smoothA * (outT - outS);
            mixS += smoothA * (mixT - mixS); byS += smoothA * (byT - byS); deltaS += smoothA * (deltaT - deltaS);
            const float xl = L[i], xr = stereoIn ? R[i] : xl;
            // 1. entrée : gain, puis le domaine de traitement
            const float gl = xl * inS, gr = xr * inS;
            float p0 = gl, p1 = gr;
            if (stereoIn && mode == midSide) { p0 = 0.5f * (gl + gr); p1 = 0.5f * (gl - gr); }
            inMs += lvlA * (0.5 * ((double) gl * gl + (double) gr * gr) - inMs);
            // le son direct, retardé de la latence (MIX, DELTA, BYPASS restent en phase)
            dry[0][(size_t) dryPos] = xl; dry[1][(size_t) dryPos] = xr;
            const int rp = (dryPos - latency + (int) dry[0].size()) % (int) dry[0].size();
            const float dl = dry[0][(size_t) rp], dr = dry[1][(size_t) rp];
            dryPos = (dryPos + 1) % (int) dry[0].size();

            // la trame STFT : les échantillons entrent, la sortie est lue au rythme du saut
            const int k = pos - (N - hop);
            float y0, y1;
            inBuf[0][(size_t) pos] = p0; inBuf[1][(size_t) pos] = stereoIn ? p1 : p0;
            if (q == lowLatency) { y0 = eq[0].process (p0, 0); y1 = stereoIn ? eq[groups > 1 ? 1 : 0].process (p1, 1) : y0; }
            else { y0 = outHop[0][(size_t) k]; y1 = stereoIn ? outHop[1][(size_t) k] : y0; }
            if (++pos == N) { frame (groups, stereoIn, disp); pos = N - hop; }

            // retour en gauche / droite
            float wl = y0, wr = y1;
            if (stereoIn && mode == midSide) { wl = y0 + y1; wr = y0 - y1; }
            wl *= trimS; wr *= trimS;
            // 6b. DENSITÉ : tout est mesuré par rapport au niveau moyen de la voix (une voix forte ou faible est traitée pareil)
            densS += smoothA * (densT - densS);
            {
                // le détecteur écoute le corps de la voix (sous ~2,5 kHz) : un S ne fait pas baisser toute la voix
                dLp += dLpA * (0.5f * (wl + wr) - dLp);
                const double e = (double) dLp * dLp;
                dEnv += dEnvA * (e - dEnv);
                if (dRef <= 0.0) { if (dEnv > 1.0e-9) dRef = dEnv; }
                else if (dEnv > dRef * 1.0e-3) dRef += dRefA * (dEnv - dRef);   // le niveau de la voix, pas des silences
                if (densS > 0.001f && dRef > 1.0e-12)
                {
                    // compression douce : seuls les moments 2 dB au-dessus du niveau moyen, 1,6:1 au plus, genou de 8 dB
                    const float over = 10.0f * (float) std::log10 ((dEnv + 1e-20) / dRef) - 2.0f;
                    constexpr float knee = 8.0f;
                    const float ov = over < -knee * 0.5f ? 0.0f : (over < knee * 0.5f ? (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee) : over);
                    const float gr = -(1.0f - 1.0f / 1.6f) * ov * densS;
                    dGr += (gr < dGr ? dAtk : dRel) * (gr - dGr);
                    const float cg = dbToGain (dGr);
                    // harmoniques : une saturation douce (un peu asymétrique, des paires et des impaires) en parallèle, sur le
                    // corps de la voix seulement (sous ~3 kHz) : ses harmoniques montent dans l'aigu, les S n'y passent pas
                    const float d = juce::jlimit (0.05f, 400.0f, 0.35f / (float) std::sqrt (dRef));
                    constexpr float bias = 0.12f;
                    const float tb = std::tanh (bias), slope = 1.0f - tb * tb;
                    const float h = 0.28f * densS;
                    float* ch[2] = { &wl, &wr };
                    for (int c = 0; c < 2; ++c)
                    {
                        const float x = *ch[c] * cg;
                        dBody[c] += dLpA * (x - dBody[c]);
                        const float xb = dBody[c];
                        const float sat = (std::tanh (xb * d + bias) - tb) / (d * slope);
                        float diff = sat - xb;
                        dDc[c] += 0.0005f * (diff - dDc[c]);
                        *ch[c] = x + h * (diff - dDc[c]);
                    }
                }
            }
            wetMs += lvlA * (0.5 * ((double) wl * wl + (double) wr * wr) - wetMs);
            // 7. sortie : DELTA (ce que le traitement change), MIX, OUTPUT, BYPASS
            const float dgl = dl * inS, dgr = dr * inS;
            const float tl = wl + deltaS * (wl - dgl - wl), tr = wr + deltaS * (wr - dgr - wr);
            float ol = dl + mixS * (tl - dl), orr = dr + mixS * (tr - dr);
            if (listenNow >= 0) { ol = lisF[1].process (lisF[0].process (tl, 0), 0); orr = lisF[1].process (lisF[0].process (tr, 1), 1); }
            ol *= outS; orr *= outS;
            ol += byS * (dl - ol); orr += byS * (dr - orr);
            L[i] = sanitize (ol);
            if (stereoIn) R[i] = sanitize (orr);
        }
        disp.inLevel.store (levelDb (inMs)); disp.outLevel.store (levelDb (wetMs));
    }

    /** niveaux moyens (≈ LUFS court terme, sans pondération) : entrée et sortie traitée, pour les calibrages SET */
    float inputLevelDb() const noexcept { return levelDb (inMs); }
    float wetLevelDb() const noexcept { return levelDb (wetMs); }

private:
    static float levelDb (double ms) noexcept { return 10.0f * (float) std::log10 (ms + 1e-12) + 0.0f; }
    static float attackMs (float p) noexcept { return 3.0f * std::pow (30.0f, juce::jlimit (0.0f, 100.0f, p) / 100.0f); }    // 3 .. 90 ms
    static float releaseMs (float p) noexcept { return 40.0f * std::pow (25.0f, juce::jlimit (0.0f, 100.0f, p) / 100.0f); }  // 40 ms .. 1 s

    // une trame : analyse, cible, correction, squash, lissage, puis filtrage (STFT) ou réglage des cloches (LOW LATENCY)
    void frame (int groups, bool stereoIn, Display& disp)
    {
        const int chans = stereoIn ? 2 : 1;
        std::array<std::array<double, kBands>, 2> pw {};
        for (int c = 0; c < chans; ++c)
        {
            auto& w = work[(size_t) c];
            for (int i = 0; i < N; ++i) w[(size_t) i] = inBuf[c][(size_t) i] * win[(size_t) i];
            std::fill (w.begin() + N, w.end(), 0.0f);
            fft->performRealOnlyForwardTransform (w.data(), true);
            auto& ps = psd[(size_t) c];
            for (int k = 0; k <= N / 2; ++k) ps[(size_t) k] = (double) w[(size_t) (2 * k)] * w[(size_t) (2 * k)] + (double) w[(size_t) (2 * k + 1)] * w[(size_t) (2 * k + 1)];
            for (int k = 1; k <= N / 2; ++k)
            {
                const int b = binBand (k);
                if (b >= 0 && binsIn[b] >= 2) pw[(size_t) c][(size_t) b] += ps[(size_t) k];
            }
            // une bande trop étroite pour la FFT (le grave) : la densité interpolée à son centre × sa largeur en cases
            for (int b = 0; b < kBands; ++b)
                if (binsIn[b] < 2)
                {
                    const double kc = (double) bandHz (b) * N / fs;
                    const int k0 = juce::jlimit (1, N / 2 - 1, (int) std::floor (kc));
                    const double f = juce::jlimit (0.0, 1.0, kc - k0);
                    const double width = (double) (bandEdgeHz (b + 1) - bandEdgeHz (b)) * N / fs;
                    pw[(size_t) c][(size_t) b] = (ps[(size_t) k0] + f * (ps[(size_t) k0 + 1] - ps[(size_t) k0])) * std::max (0.25, width);
                }
        }
        // zone traitée (FROM - TO) : fondu d'une demi-octave vers l'intérieur
        std::array<float, kBands> wz {};
        const float from = std::max (20.0f, std::min (settings.from, settings.to * 0.7f)), to = std::max (from * 1.4f, settings.to);
        for (int b = 0; b < kBands; ++b)
        {
            const float hz = bandHz (b);
            wz[(size_t) b] = std::min (juce::jlimit (0.0f, 1.0f, 2.0f * std::log2 (hz / from)), juce::jlimit (0.0f, 1.0f, -2.0f * std::log2 (hz / to)));
        }
        const float amt = juce::jlimit (0.0f, 10.0f, settings.amount);
        // le nettoyage continue de monter jusqu'à 10 (bouton magique : plus on pousse, plus la voix s'améliore)
        const float a01 = std::min (1.35f, std::pow (amt / 7.0f, 1.3f));
        const float polish = juce::jlimit (0.0f, 1.0f, (amt - 4.0f) / 6.0f);
        const float sq = juce::jlimit (0.0f, 1.0f, (amt - 7.0f) / 3.0f);
        const float down = 1.0f - std::exp (-frameSec / (attackMs (settings.attack) * 0.001f));
        const float upC = 1.0f - std::exp (-frameSec / (releaseMs (settings.release) * 0.001f));
        float meter = 0;
        for (int g = 0; g < groups; ++g)
        {
            // l'analyse du groupe : son canal, ou les deux sommés (LINKED) ; LINK rapproche les analyses séparées
            std::array<double, kBands> p {};
            for (int b = 0; b < kBands; ++b)
            {
                if (groups == 1) p[(size_t) b] = (pw[0][(size_t) b] + (chans > 1 ? pw[1][(size_t) b] : 0.0)) / (double) chans;
                else
                {
                    const double avg = 0.5 * (pw[0][(size_t) b] + pw[1][(size_t) b]);
                    p[(size_t) b] = pw[(size_t) g][(size_t) b] + (double) settings.link * (avg - pw[(size_t) g][(size_t) b]);
                }
            }
            auto& an = analysis[g];
            an.updatePower (p);
            if (an.silent) continue;   // silence : la courbe reste où elle est, la reprise repart du même son
            target[g].compute (an.slow, wz, settings.tones);
            correction[g].compute (an.fast, an.tone, an.slow, target[g].target, target[g].toneOffset, target[g].weight, a01, polish);
            squash[g].compute (an.fast, an.tone, an.slow, target[g].weight, sq, settings.squashCal);
            meter = std::max (meter, squash[g].meter);
            // volume tenu : ce qu'AETHER retire en énergie (pondérée par l'oreille) est rendu en douceur (sur ~1,5 s) ;
            // pousser AMOUNT nettoie et resserre sans rendre la voix plus petite
            {
                double pin = 0, pout = 0;
                for (int b = 0; b < kBands; ++b)
                {
                    const double pw0 = std::pow (10.0, (an.tone[(size_t) b] + earDb (bandHz (b))) / 10.0);
                    pin += pw0;
                    pout += pw0 * std::pow (10.0, (wz[(size_t) b] * (correction[g].gain[(size_t) b] + squash[g].gain[(size_t) b])) / 10.0);
                }
                const float m = pin > 1e-20 ? (float) (10.0 * std::log10 (pout / pin)) : 0.0f;
                makeup[g] += (1.0f - std::exp (-frameSec / 1.5f)) * (juce::jlimit (-8.0f, 4.0f, m) - makeup[g]);
            }
            for (int b = 0; b < kBands; ++b)
            {
                const float t = juce::jlimit (-18.0f, 12.0f, (correction[g].gain[(size_t) b] + squash[g].gain[(size_t) b] - makeup[g]) * wz[(size_t) b]);
                float& v = gainS[g][(size_t) b];
                v += (t < v ? down : upC) * (t - v);   // une coupe arrive à l'ATTACK, un retour au RELEASE
            }
        }
        // filtrage
        for (int c = 0; c < chans; ++c)
        {
            const int g = groups > 1 ? c : 0;
            if (q == lowLatency) continue;
            auto& w = work[(size_t) c];
            for (int k = 0; k <= N / 2; ++k)
            {
                const float gain = dbToGain (curve (g, binPos[(size_t) k]));
                w[(size_t) (2 * k)] *= gain; w[(size_t) (2 * k + 1)] *= gain;
            }
            fft->performRealOnlyInverseTransform (w.data());
            auto& o = ola[(size_t) c];
            for (int i = 0; i < N; ++i) o[(size_t) i] += w[(size_t) i] * win[(size_t) i] * 0.5f;   // racine de Hann² à 75 % : somme 2
            std::copy (o.begin(), o.begin() + hop, outHop[(size_t) c].begin());
            std::copy (o.begin() + hop, o.end(), o.begin());
            std::fill (o.end() - hop, o.end(), 0.0f);
        }
        if (q == lowLatency)
            for (int g = 0; g < groups; ++g) eq[g].setCurve ([this, g] (float hz) { return curve (g, juce::jlimit (0.0f, (float) (kBands - 1), bandPos (hz))); });
        // la trame suivante : on garde les N - saut derniers échantillons
        for (int c = 0; c < 2; ++c) std::copy (inBuf[c].begin() + hop, inBuf[c].end(), inBuf[c].begin());
        // l'écran (le premier groupe : LINKED, mid ou gauche)
        for (int b = 0; b < kBands; ++b)
        {
            disp.input[(size_t) b].store (analysis[0].fast[(size_t) b], std::memory_order_relaxed);
            disp.target[(size_t) b].store (target[0].target[(size_t) b], std::memory_order_relaxed);
            disp.gain[(size_t) b].store (gainS[0][(size_t) b], std::memory_order_relaxed);
            disp.tone[(size_t) b].store (target[0].toneOffset[(size_t) b], std::memory_order_relaxed);
            disp.squash[(size_t) b].store (squash[0].gain[(size_t) b], std::memory_order_relaxed);
        }
        disp.squashMeter.store (meter, std::memory_order_relaxed);
        disp.sequence.fetch_add (1, std::memory_order_release);
    }

    float curve (int g, float pos) const noexcept
    {
        const int i0 = (int) pos, i1 = std::min (kBands - 1, i0 + 1);
        const float f = pos - (float) i0;
        return gainS[g][(size_t) i0] + f * (gainS[g][(size_t) i1] - gainS[g][(size_t) i0]);
    }
    int binBand (int k) const noexcept
    {
        const double hz = (double) k * fs / N;
        if (hz < 20.0 || hz >= 20000.0) return -1;
        return juce::jlimit (0, kBands - 1, (int) std::floor ((double) kBands * std::log (hz / 20.0) / std::log (1000.0)));
    }

    double fs = 48000.0;
    int q = normal, nch = 2, N = 1024, hop = 256, order = 10, latency = 1024, pos = 768, dryPos = 0;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> win, binPos;
    std::array<std::vector<double>, 2> psd;
    int binsIn[kBands] {};
    std::vector<float> inBuf[2], ola[2], outHop[2], dry[2];
    std::array<std::vector<float>, 2> work;
    SpectralAnalysis analysis[2];
    TargetEngine target[2];
    CorrectionEngine correction[2];
    SquashEngine squash[2];
    MinPhaseEq eq[2];
    std::array<float, kBands> gainS[2] {};
    float makeup[2] { 0.0f, 0.0f };
    Settings settings;
    float frameSec = 0.005f, smoothA = 0.001f, lvlA = 0.0001f;
    double dEnv = 0.0, dRef = 0.0;
    float dLp = 0.0f, dLpA = 0.3f, dBody[2] { 0.0f, 0.0f };
    float dEnvA = 0.002f, dRefA = 0.00001f, dAtk = 0.005f, dRel = 0.0001f, dGr = 0.0f, dDc[2] { 0.0f, 0.0f }, densS = 0.0f;
    float inS = 1, trimS = 1, outS = 1, mixS = 1, byS = 0, deltaS = 0;
    double inMs = 1e-8, wetMs = 1e-8;
    onirique::Biquad lisF[2];
    int listenNow = -1;
    float listenHz = 0.0f;
    bool first = true;
};
} // namespace aether
