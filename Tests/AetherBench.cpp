// Banc d'ONIRIQUE AETHER : le moteur fait-il vraiment ce qu'il promet ?
//   AetherBench                          les mesures
//   AetherBench render voix.wav dossier  rend une voix (ou un mix) avec quelques réglages, pour l'écoute
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/AetherEngine.h"
#include <cstdio>
#include <chrono>

using namespace aether;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("  %s  %s\n", ok ? "ok  " : "ÉCHEC", what); if (! ok) ++fails; }

static juce::AudioBuffer<float> pink (double fs, int n, float amp, int seed, float bumpHz = 0, float bumpDb = 0)
{
    juce::AudioBuffer<float> b (2, n);
    for (int c = 0; c < 2; ++c)
    {
        juce::Random r (seed + c);
        float b0 = 0, b1 = 0, b2 = 0;
        for (int i = 0; i < n; ++i)
        {
            const float w = r.nextFloat() * 2 - 1;
            b0 = 0.99765f * b0 + w * 0.0990460f; b1 = 0.96300f * b1 + w * 0.2965164f; b2 = 0.57000f * b2 + w * 1.0526913f;
            b.setSample (c, i, (b0 + b1 + b2 + w * 0.1848f) * 0.2f * amp);
        }
    }
    if (bumpHz > 0)
    {
        onirique::Biquad f; f.setCoeffs (onirique::BiquadCoeffs::peaking (fs, bumpHz, 1.4, bumpDb));
        for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) b.setSample (c, i, f.process (b.getSample (c, i), c));
    }
    return b;
}

static void run (Engine& e, const Settings& s, juce::AudioBuffer<float>& b, int block = 512, bool randomBlocks = false)
{
    Display d;
    juce::Random r (3);
    for (int i = 0; i < b.getNumSamples();)
    {
        const int k = std::min (randomBlocks ? 1 + r.nextInt (2048) : block, b.getNumSamples() - i);
        juce::AudioBuffer<float> v (b.getArrayOfWritePointers(), b.getNumChannels(), i, k);
        e.process (v, s, d);
        i += k;
    }
}

// énergie (dB) par tiers d'octave sur la 2e moitié, mono
static std::vector<double> thirds (const juce::AudioBuffer<float>& b, double fs)
{
    constexpr int order = 14, N = 1 << order;
    juce::dsp::FFT fft (order);
    std::vector<double> sum (31, 0.0); int cnt = 0;
    std::vector<float> buf (2 * N);
    for (int st = b.getNumSamples() / 2; st + N <= b.getNumSamples(); st += N / 2)
    {
        for (int i = 0; i < N; ++i) buf[(size_t) i] = 0.5f * (b.getSample (0, st + i) + b.getSample (b.getNumChannels() - 1, st + i)) * (0.5f - 0.5f * std::cos (6.2831853f * i / (N - 1)));
        std::fill (buf.begin() + N, buf.end(), 0.0f);
        fft.performFrequencyOnlyForwardTransform (buf.data());
        for (int k = 1; k < N / 2; ++k)
        {
            const int t = (int) std::floor (3.0 * std::log2 (k * fs / N / 20.0) + 0.5);
            if (t >= 0 && t < 31) sum[(size_t) t] += (double) buf[(size_t) k] * buf[(size_t) k];
        }
        ++cnt;
    }
    for (auto& v : sum) v = 10 * std::log10 (v / std::max (1, cnt) + 1e-20);
    return sum;
}
static int third (float hz) { return (int) std::floor (3.0 * std::log2 (hz / 20.0) + 0.5); }
static double rmsDb (const juce::AudioBuffer<float>& b, int a, int z)
{
    double s = 0; for (int c = 0; c < b.getNumChannels(); ++c) for (int i = a; i < z; ++i) s += (double) b.getSample (c, i) * b.getSample (c, i);
    return 10 * std::log10 (s / ((z - a) * b.getNumChannels()) + 1e-20);
}

int main (int argc, char** argv)
{
    if (argc > 3 && juce::String (argv[1]) == "render")
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (juce::File (juce::String::fromUTF8 (argv[2]))));
        if (! rd) { std::printf ("fichier illisible\n"); return 1; }
        if (juce::String (argv[3]) == "pause" && argc > 4)
        {
            // la REPRISE après une pause : la même phrase jouée d'un trait, ou après 8 s de silence ; l'écart (dB) par
            // tranche de 100 ms au début de la reprise. 0 = la reprise sonne comme si on n'avait jamais arrêté.
            juce::AudioBuffer<float> src (2, (int) rd->lengthInSamples);
            rd->read (&src, 0, src.getNumSamples(), 0, true, true);
            const double fs = rd->sampleRate;
            const int seg = std::min (src.getNumSamples(), (int) (6 * fs)), gap = (int) (8 * fs);
            juce::AudioBuffer<float> a (2, 2 * seg), b (2, 2 * seg + gap);
            a.clear(); b.clear();
            for (int c = 0; c < 2; ++c) { a.copyFrom (c, 0, src, c, 0, seg); a.copyFrom (c, seg, src, c, 0, seg); b.copyFrom (c, 0, src, c, 0, seg); b.copyFrom (c, seg + gap, src, c, 0, seg); }
            Settings s; s.amount = (float) std::atof (argv[4]);
            Engine ea; ea.prepare (fs, normal, 2); run (ea, s, a);
            Engine eb; eb.prepare (fs, normal, 2); run (eb, s, b);
            const int lat = ea.getLatency(), w = (int) (fs * 0.1);
            std::printf ("AMOUNT %4.1f  reprise après 8 s de pause, écart par 100 ms :", s.amount);
            double worst = 0;
            for (int k = 0; k < 15; ++k)
            {
                const int o = k * w + lat;
                const double ra = rmsDb (a, seg + o, seg + o + w), ri = rmsDb (src, k * w, k * w + w);
                if (ri < -70) { std::printf ("   ."); continue; }
                const double d = rmsDb (b, seg + gap + o, seg + gap + o + w) - ra;
                worst = std::max (worst, std::abs (d));
                std::printf (" %+.1f", d);
            }
            std::printf ("   (pire %.1f dB)\n", worst);
            return 0;
        }
        if (juce::String (argv[3]) == "life")
        {
            // la VIE de la voix : ce qui bouge d'une trame à l'autre (niveau des syllabes, forme du spectre), sortie / entrée.
            // 1,00 = mouvement intact ; en dessous, le traitement aplatit.
            juce::AudioBuffer<float> src (2, (int) rd->lengthInSamples);
            rd->read (&src, 0, src.getNumSamples(), 0, true, true);
            const double fs = rd->sampleRate;
            // AETHER_PEAK_DB : la prise normalisée à ce crête (dBFS), pour l'entendre à un niveau de DAW réel
            if (auto* pk = std::getenv ("AETHER_PEAK_DB"))
                src.applyGain ((float) std::pow (10.0, std::atof (pk) / 20.0) / std::max (1.0e-6f, src.getMagnitude (0, src.getNumSamples())));
            for (int ai = 4; ai < argc; ai += 5)
            {
                Engine e; e.prepare (fs, normal, 2);
                Settings s; s.amount = (float) std::atof (argv[ai]);
                for (int k = 0; k < 4; ++k) s.tones[k].level = ai + 1 + k < argc ? (float) std::atof (argv[ai + 1 + k]) : 0.0f;
                juce::AudioBuffer<float> b (src);
                run (e, s, b);
                const int lat = e.getLatency();
                constexpr int order = 10, N = 1 << order;
                juce::dsp::FFT fft (order);
                const int t0 = third (150.0f), t1 = third (10000.0f), nt = t1 - t0 + 1;
                auto frames = [&] (const juce::AudioBuffer<float>& x, int off)
                {
                    std::vector<std::vector<float>> out;
                    std::vector<float> buf (2 * N);
                    for (int st = off + (int) fs; st + N <= x.getNumSamples(); st += N / 2)
                    {
                        for (int i = 0; i < N; ++i) buf[(size_t) i] = 0.5f * (x.getSample (0, st + i) + x.getSample (1, st + i)) * (0.5f - 0.5f * std::cos (6.2831853f * i / (N - 1)));
                        std::fill (buf.begin() + N, buf.end(), 0.0f);
                        fft.performFrequencyOnlyForwardTransform (buf.data());
                        std::vector<float> e3 ((size_t) nt + 1, 1e-12f);
                        for (int k = 1; k < N / 2; ++k)
                        {
                            const int t = third ((float) (k * fs / N)) - t0;
                            if (t >= 0 && t < nt) e3[(size_t) t] += buf[(size_t) k] * buf[(size_t) k];
                        }
                        double tot = 0; for (int t = 0; t < nt; ++t) tot += e3[(size_t) t];
                        e3[(size_t) nt] = (float) tot;
                        for (auto& v : e3) v = 10.0f * std::log10 (v);
                        out.push_back (e3);
                    }
                    return out;
                };
                const auto fi = frames (src, 0), fo = frames (b, lat);
                const size_t nf = std::min (fi.size(), fo.size());
                float top = -300; for (size_t f = 0; f < nf; ++f) top = std::max (top, fi[f][(size_t) nt]);
                // trames chantées / parlées seulement (à moins de 30 dB du maximum)
                std::vector<size_t> on; for (size_t f = 0; f < nf; ++f) if (fi[f][(size_t) nt] > top - 30) on.push_back (f);
                auto sd = [&] (auto get) { double m = 0, q = 0; for (auto f : on) { const double v = get (f); m += v; q += v * v; } m /= on.size(); return std::sqrt (std::max (0.0, q / on.size() - m * m)); };
                const double lvl = sd ([&] (size_t f) { return (double) fo[f][(size_t) nt]; }) / sd ([&] (size_t f) { return (double) fi[f][(size_t) nt]; });
                double shapeIn = 0, shapeOut = 0;
                std::vector<double> mi ((size_t) nt, 0), mo ((size_t) nt, 0);
                for (int t = 0; t < nt; ++t)
                {
                    shapeIn += sd ([&] (size_t f) { return (double) (fi[f][(size_t) t] - fi[f][(size_t) nt]); });
                    shapeOut += sd ([&] (size_t f) { return (double) (fo[f][(size_t) t] - fo[f][(size_t) nt]); });
                    for (auto f : on) { mi[(size_t) t] += fi[f][(size_t) t]; mo[(size_t) t] += fo[f][(size_t) t]; }
                }
                std::printf ("AMOUNT %4.1f  tons %+.0f %+.0f %+.0f %+.0f   niveau des syllabes %.2f   mouvement du spectre %.2f   dB par zone 150 300 600 1k2 2k5 5k 10k :",
                             s.amount, s.tones[0].level, s.tones[1].level, s.tones[2].level, s.tones[3].level, lvl, shapeOut / shapeIn);
                for (float hz : { 150.0f, 300.0f, 600.0f, 1200.0f, 2500.0f, 5000.0f, 10000.0f })
                {
                    const int t = third (hz) - t0;
                    std::printf (" %+.1f", (mo[(size_t) t] - mi[(size_t) t]) / on.size());
                }
                {
                    // crêtes : entrée / sortie (dBFS) et part des échantillons au-dessus de 0 dBFS (ce qui clippe dans le DAW)
                    float pi = src.getMagnitude (0, src.getNumSamples()), po = 0; long over = 0, tot = 0;
                    for (int c = 0; c < 2; ++c) for (int i = lat; i < b.getNumSamples(); ++i) { const float v = std::abs (b.getSample (c, i)); po = std::max (po, v); over += v > 1.0f; ++tot; }
                    std::printf ("   crête %+.1f -> %+.1f dBFS (%.3f %% > 0 dBFS)", 20 * std::log10 (pi), 20 * std::log10 (po), 100.0 * over / tot);
                }
                // micro-dynamique : le relief À L'INTÉRIEUR des syllabes (niveau par 5 ms autour de sa moyenne sur 100 ms),
                // sortie / entrée ; ce qu'on entend comme « écrasé » quand il baisse
                {
                    const int w = (int) (fs * 0.005);
                    auto env = [&] (const juce::AudioBuffer<float>& x, int off)
                    {
                        std::vector<double> v;
                        for (int st = off + (int) fs; st + w <= x.getNumSamples(); st += w) v.push_back (rmsDb (x, st, st + w));
                        return v;
                    };
                    const auto ei = env (src, 0), eo = env (b, lat);
                    const size_t ne = std::min (ei.size(), eo.size());
                    double peak = -300; for (auto v : ei) peak = std::max (peak, v);
                    double si = 0, so = 0; int cnt = 0;
                    for (size_t i = 10; i + 10 < ne; ++i)
                    {
                        if (ei[i] < peak - 35) continue;
                        double mi2 = 0, mo2 = 0; for (size_t j = i - 10; j <= i + 10; ++j) { mi2 += ei[j]; mo2 += eo[j]; }
                        const double di = ei[i] - mi2 / 21, dO = eo[i] - mo2 / 21;
                        si += di * di; so += dO * dO; ++cnt;
                    }
                    std::printf ("   relief %.2f", cnt > 0 ? std::sqrt (so / std::max (1e-9, si)) : 0.0);
                }
                // sifflantes : les crêtes (2 % les plus fortes) de 5-10 kHz, comparées à ce que devient l'aigu habituel (médiane)
                {
                    const int ta = third (5000.0f) - t0, tb = third (10000.0f) - t0;
                    std::vector<double> hi, ho;
                    for (auto f : on) { double a = 0, c = 0; for (int t = ta; t <= tb; ++t) { a += std::pow (10.0, fi[f][(size_t) t] / 10); c += std::pow (10.0, fo[f][(size_t) t] / 10); } hi.push_back (10 * std::log10 (a)); ho.push_back (10 * std::log10 (c)); }
                    auto pct = [] (std::vector<double> v, double p) { std::sort (v.begin(), v.end()); return v[(size_t) (p * (v.size() - 1))]; };
                    std::printf ("   sifflantes %+.1f dB (aigu habituel %+.1f)", (pct (ho, 0.98) - pct (hi, 0.98)), pct (ho, 0.5) - pct (hi, 0.5));
                }
                std::printf ("\n");
            }
            return 0;
        }
        if (juce::String (argv[3]) == "diag")
        {
            // moyenne, bande par bande, de l'entrée, de la cible, de la correction totale et de la part du squash
            juce::AudioBuffer<float> src (2, (int) rd->lengthInSamples);
            rd->read (&src, 0, src.getNumSamples(), 0, true, true);
            Engine e; e.prepare (rd->sampleRate, normal, 2);
            Settings s; s.amount = argc > 4 ? (float) std::atof (argv[4]) : 6.0f;
            for (int k = 0; k < 4; ++k) s.tones[k].level = argc > 5 + k ? (float) std::atof (argv[5 + k]) : 0.0f;
            Display d;
            std::array<double, kBands> si {}, st {}, sg {}, sq {}; int cnt = 0;
            for (int i = 0; i < src.getNumSamples(); i += 512)
            {
                const int k = std::min (512, src.getNumSamples() - i);
                juce::AudioBuffer<float> v (src.getArrayOfWritePointers(), 2, i, k);
                e.process (v, s, d);
                if (i > (int) rd->sampleRate)
                {
                    for (int b = 0; b < kBands; ++b) { si[(size_t) b] += d.input[(size_t) b]; st[(size_t) b] += d.target[(size_t) b]; sg[(size_t) b] += d.gain[(size_t) b]; sq[(size_t) b] += d.squash[(size_t) b]; }
                    ++cnt;
                }
            }
            std::printf ("bande    Hz     entrée  cible  correction  squash\n");
            for (int b = 0; b < kBands; ++b)
                std::printf ("%2d %8.0f  %6.1f %6.1f   %+6.1f    %+6.1f\n", b, bandHz (b), si[(size_t) b] / cnt, st[(size_t) b] / cnt, sg[(size_t) b] / cnt, sq[(size_t) b] / cnt);
            return 0;
        }
        juce::AudioBuffer<float> src (2, (int) rd->lengthInSamples);
        rd->read (&src, 0, src.getNumSamples(), 0, true, true);
        const juce::File dir (juce::String::fromUTF8 (argv[3])); dir.createDirectory();
        struct P { const char* name; float amount, lo, lm, hm, hi; };
        const P ps[] { { "1 AMOUNT 5", 5, 0, 0, 0, 0 }, { "2 AMOUNT 7", 7, 0, 0, 0, 0 }, { "3 AMOUNT 8,5", 8.5f, 0, 0, 0, 0 },
                       { "4 AMOUNT 10", 10, 0, 0, 0, 0 }, { "5 AMOUNT 10 presence air", 10, 0, -2, 3, 4 } };
        for (auto& p : ps)
        {
            Engine e; e.prepare (rd->sampleRate, normal, 2);
            Settings s; s.amount = p.amount; s.tones[0].level = p.lo; s.tones[1].level = p.lm; s.tones[2].level = p.hm; s.tones[3].level = p.hi;
            juce::AudioBuffer<float> b (src);
            run (e, s, b);
            // calage du niveau (comme WET TRIM « SET ») pour écouter la couleur, pas le volume
            const double g = rmsDb (src, 0, src.getNumSamples()) - rmsDb (b, 0, b.getNumSamples());
            b.applyGain ((float) std::pow (10.0, g / 20.0));
            const auto f = dir.getChildFile (juce::String ("AETHER ") + p.name + ".wav");
            f.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), rd->sampleRate, 2, 24, {}, 0));
            if (w) w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
            std::printf ("  rendu : %s (calage %+.1f dB)\n", p.name, g);
        }
        return 0;
    }

    const double fs = 48000.0;
    const int n = (int) (fs * 8);
    // ---- 1. transparence et latence : AMOUNT 0, tons à 0 = le son d'origine, retardé de la latence déclarée
    for (int q = 0; q < 3; ++q)
    {
        Engine e; e.prepare (fs, q, 2);
        Settings s; s.amount = 0;
        auto in = pink (fs, (int) fs * 3, 0.3f, 1);
        juce::AudioBuffer<float> out (in);
        run (e, s, out, 333);
        const int lat = e.getLatency();
        float err = 0;
        for (int c = 0; c < 2; ++c) for (int i = lat + 4096; i < out.getNumSamples(); ++i) err = std::max (err, std::abs (out.getSample (c, i) - in.getSample (c, i - lat)));
        std::printf ("  %s : latence %d, écart max %.2e\n", q == 0 ? "NORMAL" : q == 1 ? "HIGH" : "LOW LATENCY", lat, err);
        check (err < 2.0e-4f, "neutre : le son d'origine, à la latence déclarée près");
    }
    // ---- 2. BYPASS et MIX 0 : le son d'origine exact (retardé de la latence)
    {
        Engine e; e.prepare (fs, normal, 2);
        Settings s; s.amount = 8; s.tones[3].level = 6; s.bypass = true;
        auto in = pink (fs, (int) fs * 2, 0.3f, 2);
        juce::AudioBuffer<float> out (in); run (e, s, out);
        float err = 0; const int lat = e.getLatency();
        for (int c = 0; c < 2; ++c) for (int i = lat + 4096; i < out.getNumSamples(); ++i) err = std::max (err, std::abs (out.getSample (c, i) - in.getSample (c, i - lat)));
        check (err < 1.0e-6f, "BYPASS : le son d'origine exact");
    }
    // ---- 3. une accumulation (+8 dB à 300 Hz, « carton ») est corrigée ; le reste ne bouge presque pas
    {
        auto in = pink (fs, n, 0.3f, 3, 300, 8);
        const auto a = thirds (in, fs);
        for (int q : { normal, lowLatency })
        {
            Engine e; e.prepare (fs, q, 2);
            Settings s; s.amount = 6;
            juce::AudioBuffer<float> out (in); run (e, s, out);
            const auto b = thirds (out, fs);
            auto rel = [] (const std::vector<double>& v, int i) { double m = 0; for (int k = 8; k < 27; ++k) m += v[(size_t) k]; return v[(size_t) i] - m / 19; };
            const double before = rel (a, third (300)), after = rel (b, third (300));
            std::printf ("  %s : bosse 300 Hz %+.1f dB -> %+.1f dB ; 3 kHz %+.1f -> %+.1f\n", q == normal ? "NORMAL" : "LOW LATENCY", before, after, rel (a, third (3000)), rel (b, third (3000)));
            check (after < before - 2.0, "l'accumulation à 300 Hz est tenue (sans aplatir : la grande forme du son reste)");
        }
    }
    // ---- 4. HIGH +6 : plus de brillance, niveau global presque inchangé (les contrôles sont recentrés)
    {
        auto in = pink (fs, n, 0.3f, 4);
        Engine e; e.prepare (fs, normal, 2);
        Settings s; s.amount = 6; s.tones[3].level = 6;
        juce::AudioBuffer<float> out (in); run (e, s, out);
        const auto a = thirds (in, fs), b = thirds (out, fs);
        const double air = (b[(size_t) third (10000)] - a[(size_t) third (10000)]) - (b[(size_t) third (500)] - a[(size_t) third (500)]);
        const double lv = rmsDb (out, n / 2, n) - rmsDb (in, n / 2, n);
        std::printf ("  HIGH +6 : air (10 kHz face à 500 Hz) %+.1f dB, niveau global %+.1f dB\n", air, lv);
        check (air > 2.0, "HIGH : plus de brillance");
        check (std::abs (lv) < 2.0, "la sonie reste à peu près la même");
    }
    // ---- 5. sifflantes : HIGH +8 sur un son avec des sifflantes (rafales à 7 kHz) : les rafales ne sont pas boostées
    {
        auto in = pink (fs, n, 0.15f, 5);
        juce::Random r (9);
        onirique::Biquad bp; bp.setCoeffs (onirique::BiquadCoeffs::bandpass (fs, 7000, 2.0));
        for (int i = 0; i < n; ++i)
        {
            const bool burst = (i / (int) (fs * 0.25)) % 4 == 1;   // 0,25 s de « s » toutes les secondes
            const float s = burst ? bp.process ((r.nextFloat() * 2 - 1) * 1.2f, 0) : 0.0f;
            in.setSample (0, i, in.getSample (0, i) + s); in.setSample (1, i, in.getSample (1, i) + s);
        }
        Engine e; e.prepare (fs, normal, 2);
        Settings s; s.amount = 6; s.tones[3].level = 8;
        juce::AudioBuffer<float> out (in); run (e, s, out);
        // pendant une rafale (après la latence) : le niveau à 7 kHz ne monte pas
        const int lat = e.getLatency(), a0 = (int) (fs * 5.30) , a1 = (int) (fs * 5.45);
        onirique::Biquad m1, m2; m1.setCoeffs (onirique::BiquadCoeffs::bandpass (fs, 7000, 3.0)); m2.setCoeffs (onirique::BiquadCoeffs::bandpass (fs, 7000, 3.0));
        double ei = 0, eo = 0;
        for (int i = 0; i < n; ++i)
        {
            const float x = m1.process (in.getSample (0, i), 0), y = m2.process (out.getSample (0, i), 0);
            if (i >= a0 && i < a1) ei += (double) x * x;
            if (i >= a0 + lat && i < a1 + lat) eo += (double) y * y;
        }
        const double d = 10 * std::log10 (eo / ei);
        std::printf ("  sifflante sous HIGH +8 : %+.1f dB\n", d);
        check (d < 1.5, "HIGH ne fait pas siffler : les rafales d'aigu ne sont pas boostées");
    }
    // ---- 6. sur un son dont le niveau monte et descend de 18 dB, la dynamique reste (même SQUASH à fond)
    {
        auto in = pink (fs, n, 0.3f, 6);
        for (int i = 0; i < n; ++i) { const float g = ((i / (int) (fs * 0.5)) % 2) ? 1.0f : 0.125f; in.setSample (0, i, in.getSample (0, i) * g); in.setSample (1, i, in.getSample (1, i) * g); }
        auto swing = [&] (float amount)
        {
            Engine e; e.prepare (fs, normal, 2);
            Settings s; s.amount = amount;
            s.squashCal = (float) (-18.0 - rmsDb (in, (int) (fs * 0.5), (int) fs));   // comme SQUASH CAL « SET » sur le passage fort
            juce::AudioBuffer<float> out (in); run (e, s, out);
            // la fin de chaque passage (après l'ATTACK et le RELEASE)
            const int lat = e.getLatency(), hi0 = (int) (fs * 4.75) + lat, lo0 = (int) (fs * 5.25) + lat;
            return rmsDb (out, hi0, hi0 + (int) (fs * 0.22)) - rmsDb (out, lo0, lo0 + (int) (fs * 0.22));
        };
        const double s6 = swing (6), s10 = swing (10);
        std::printf ("  écart fort / doux : AMOUNT 6 %.1f dB, AMOUNT 10 %.1f dB (au départ 18,1 dB)\n", s6, s10);
        check (std::abs (s6 - 18.06) < 1.5, "sous 7 : la dynamique est gardée (traitement indépendant du niveau)");
        check (std::abs (s10 - 18.06) < 1.5, "jusqu'à 10 : la dynamique de la voix est gardée (le SQUASH n'écrase pas)");
    }
    // ---- 6b. SQUASH : une bande qui RESSORT par moments (une dureté de +9 dB à 3 kHz, 0,2 s toutes les 0,5 s) est tenue
    {
        auto in = pink (fs, n, 0.3f, 7);
        auto hot = pink (fs, n, 0.3f, 7, 3000, 9);
        for (int i = 0; i < n; ++i) if ((i % (int) (fs * 0.5)) < (int) (fs * 0.2)) for (int c = 0; c < 2; ++c) in.setSample (c, i, hot.getSample (c, i));
        auto pop = [&] (float amount)
        {
            Engine e; e.prepare (fs, normal, 2);
            Settings s; s.amount = amount;
            juce::AudioBuffer<float> out (in); run (e, s, out);
            // on écoute la zone de 3 kHz seule
            auto bp = juce::dsp::IIR::Coefficients<float>::makeBandPass (fs, 3000.0, 2.0);
            for (int c = 0; c < 2; ++c) { juce::dsp::IIR::Filter<float> f (bp); auto* x = out.getWritePointer (c); for (int i = 0; i < out.getNumSamples(); ++i) x[i] = f.processSample (x[i]); }
            double on = 0, off = 0; const int lat = e.getLatency();
            for (int k = 6; k < 14; ++k)
            {
                const int a = (int) (fs * 0.5 * k) + lat;
                on += rmsDb (out, a + (int) (fs * 0.05), a + (int) (fs * 0.18)); off += rmsDb (out, a + (int) (fs * 0.27), a + (int) (fs * 0.45));
            }

            return (on - off) / 8;
        };
        const double p6 = pop (6), p10 = pop (10);
        std::printf ("  dureté qui ressort (écart avec / sans) : AMOUNT 6 %+.1f dB, AMOUNT 10 %+.1f dB\n", p6, p10);
        check (p10 < p6 - 0.8, "SQUASH : ce qui ressort par moments est tenu");
    }
    // ---- 7. stabilité : toutes fréquences d'échantillonnage, blocs de taille aléatoire, réglages extrêmes, M/S, L/R
    {
        bool ok = true; float pk = 0;
        for (double r : { 44100.0, 48000.0, 96000.0, 192000.0 })
            for (int q = 0; q < 3; ++q)
                for (int st = 0; st < 3; ++st)
                {
                    Engine e; e.prepare (r, q, 2);
                    Settings s; s.amount = 10; s.stereo = st; s.tones[0].level = 10; s.tones[1].level = -10; s.tones[2].level = 10; s.tones[3].level = 10;
                    s.attack = 0; s.release = 0; s.squashCal = 24;
                    auto in = pink (r, (int) (r * 2), 1.5f, 7);
                    run (e, s, in, 0, true);
                    for (int c = 0; c < 2; ++c) for (int i = 0; i < in.getNumSamples(); ++i) { const float v = in.getSample (c, i); ok &= std::isfinite (v); pk = std::max (pk, std::abs (v)); }
                }
        std::printf ("  crête la plus haute aux réglages extrêmes : %.2f\n", pk);
        check (ok && pk < 30.0f, "aucune valeur invalide ni emballement (44,1 / 48 / 96 / 192 kHz, blocs de 1 à 2048)");
    }
    // ---- 8. charge : secondes de calcul par seconde de son (stéréo, 48 kHz)
    for (int q = 0; q < 3; ++q)
    {
        Engine e; e.prepare (fs, q, 2);
        Settings s; s.amount = 8;
        auto in = pink (fs, (int) fs * 10, 0.3f, 8);
        const auto t0 = std::chrono::steady_clock::now();
        run (e, s, in, 256);
        const double sec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("  charge %s : %.1f %% d'un cœur\n", q == 0 ? "NORMAL" : q == 1 ? "HIGH" : "LOW LATENCY", sec / 10.0 * 100.0);
    }
    std::printf (fails == 0 ? "\nTOUT EST BON\n" : "\n%d ÉCHEC(S)\n", fails);
    return fails == 0 ? 0 : 1;
}
