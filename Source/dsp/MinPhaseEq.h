#pragma once

#include <array>
#include <complex>
#include <juce_core/juce_core.h>
#include "Biquad.h"
#include "Bands.h"

//==============================================================================
//  Filtrage LOW LATENCY : 30 cloches à phase minimale (tiers d'octave, 25 Hz – 20 kHz) en cascade, sans aucune latence.
//  Les gains des cloches sortent de moindres carrés régularisés : la réponse est demandée en 3 points par tiers d'octave
//  et la régularisation interdit les gains qui oscillent d'une cloche à l'autre ; M = (BᵀB + λI)⁻¹Bᵀ est calculée une
//  fois dans prepare() ; chaque mise à jour n'est qu'un produit matrice-vecteur, puis une passe d'affinage.
//==============================================================================
namespace aether
{
class MinPhaseEq
{
public:
    static constexpr int kBells = 30, kPts = 3 * kBells;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        constexpr double g0 = 12.0, lambda = 0.015;
        for (int j = 0; j < kBells; ++j)
        {
            const auto c = onirique::BiquadCoeffs::peaking (fs, centre (j), kQ, g0);
            for (int k = 0; k < kPts; ++k) B[k][j] = magDb (c, ptW (k)) / g0;
        }
        double A[kBells][2 * kBells] {};
        for (int i = 0; i < kBells; ++i)
        {
            for (int j = 0; j < kBells; ++j) { double v = 0; for (int k = 0; k < kPts; ++k) v += B[k][i] * B[k][j]; A[i][j] = v; }
            A[i][i] += lambda * (double) kPts;
            A[i][kBells + i] = 1.0;
        }
        for (int col = 0; col < kBells; ++col)
        {
            int piv = col;
            for (int r = col + 1; r < kBells; ++r) if (std::abs (A[r][col]) > std::abs (A[piv][col])) piv = r;
            if (piv != col) for (int k = 0; k < 2 * kBells; ++k) std::swap (A[col][k], A[piv][k]);
            const double d = A[col][col];
            for (int k = 0; k < 2 * kBells; ++k) A[col][k] /= d;
            for (int r = 0; r < kBells; ++r)
                if (r != col) { const double f = A[r][col]; if (f != 0.0) for (int k = 0; k < 2 * kBells; ++k) A[r][k] -= f * A[col][k]; }
        }
        for (int i = 0; i < kBells; ++i)
            for (int k = 0; k < kPts; ++k) { double v = 0; for (int j = 0; j < kBells; ++j) v += A[i][kBells + j] * B[k][j]; M[i][k] = v; }
        for (auto& c : ch) for (auto& f : c) f.reset();
        setCurve ([] (float) { return 0.0f; });
    }

    /** la courbe voulue (dB), donnée par une fonction de la fréquence */
    template <typename CurveFn>
    void setCurve (CurveFn&& curveDb) noexcept
    {
        std::array<double, kPts> td {};
        for (int k = 0; k < kPts; ++k) td[(size_t) k] = curveDb ((float) ptHz (k));
        std::array<double, kBells> g {};
        for (int i = 0; i < kBells; ++i) { double v = 0; for (int k = 0; k < kPts; ++k) v += M[i][k] * td[(size_t) k]; g[(size_t) i] = juce::jlimit (-24.0, 18.0, v); }
        for (int b = 0; b < kBells; ++b) coeffs[(size_t) b] = onirique::BiquadCoeffs::peaking (fs, centre (b), kQ, g[(size_t) b]);
        // affinage : l'écart restant (les cloches ne s'additionnent pas tout à fait en dB)
        std::array<double, kPts> err {};
        for (int k = 0; k < kPts; ++k) { double db = 0; for (int j = 0; j < kBells; ++j) db += B[k][j] * g[(size_t) j]; err[(size_t) k] = td[(size_t) k] - db; }
        for (int i = 0; i < kBells; ++i) { double v = 0; for (int k = 0; k < kPts; ++k) v += M[i][k] * err[(size_t) k]; g[(size_t) i] = juce::jlimit (-24.0, 18.0, g[(size_t) i] + v); }
        for (int b = 0; b < kBells; ++b)
        {
            coeffs[(size_t) b] = onirique::BiquadCoeffs::peaking (fs, centre (b), kQ, g[(size_t) b]);
            for (auto& c : ch) c[(size_t) b].setCoeffs (coeffs[(size_t) b]);
        }
    }

    inline float process (float x, int c) noexcept
    {
        auto& fl = ch[(size_t) c];
        for (int b = 0; b < kBells; ++b) x = fl[(size_t) b].process (x, 0);
        return x;
    }

private:
    static constexpr double kQ = 2.4;
    double centre (int b) const noexcept { return std::min (25.0 * std::pow (2.0, (double) b / 3.0), fs * 0.45); }
    double ptHz (int k) const noexcept { return std::min (25.0 * std::pow (2.0, ((double) k - 1.0) / 9.0), fs * 0.45); }
    double ptW (int k) const noexcept { return 2.0 * 3.14159265358979 * ptHz (k) / fs; }
    static double magDb (const onirique::BiquadCoeffs& c, double w) noexcept
    {
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
        return 20.0 * std::log10 (std::abs ((c.b0 + c.b1 * z1 + c.b2 * z2) / (1.0 + c.a1 * z1 + c.a2 * z2)));
    }

    double fs = 48000.0;
    double B[kPts][kBells] {}, M[kBells][kPts] {};
    std::array<onirique::BiquadCoeffs, kBells> coeffs {};
    std::array<std::array<onirique::Biquad, kBells>, 2> ch;
};
} // namespace aether
