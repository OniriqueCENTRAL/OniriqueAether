#pragma once

#include <cmath>
#include <algorithm>

//==============================================================================
//  Les 40 bandes perceptives d'AETHER : 20 Hz – 20 kHz en échelle logarithmique (un quart d'octave chacune environ).
//  Toutes les décisions (analyse, cible, correction, squash) se prennent sur ces bandes ; la courbe finale est ensuite
//  interpolée finement (en fréquence logarithmique) pour le filtrage.
//==============================================================================
namespace aether
{
static constexpr int kBands = 40;

inline float bandEdgeHz (int i) noexcept { return 20.0f * std::pow (1000.0f, (float) i / (float) kBands); }      // 0..kBands
inline float bandHz (int b) noexcept { return 20.0f * std::pow (1000.0f, ((float) b + 0.5f) / (float) kBands); }  // centre
inline float bandOct (int b) noexcept { return std::log2 (bandHz (b) / 1000.0f); }                                // octaves autour de 1 kHz
/** position (en bandes, fractionnaire) d'une fréquence */
inline float bandPos (float hz) noexcept { return (float) kBands * std::log (std::max (1.0f, hz) / 20.0f) / std::log (1000.0f) - 0.5f; }

/** Sensibilité de l'oreille (dB, 0 vers 1 kHz) : une courbe d'égale sonie simplifiée (≈ 70 phones). Sert à pondérer
    ce que l'on « entend » d'un spectre, et à placer les seuils du SQUASH. */
inline float earDb (float hz) noexcept
{
    const float o = std::log2 (std::max (20.0f, hz) / 1000.0f);
    float db = 0.0f;
    db -= 9.0f * std::max (0.0f, -o - 1.0f) * std::max (0.0f, -o - 1.0f) / 4.0f;   // moins sensible dans le grave
    db += 4.0f * std::exp (-0.5f * std::pow ((o - 1.8f) / 0.9f, 2.0f));             // le creux de 3-4 kHz (très sensible)
    db -= 6.0f * std::max (0.0f, o - 3.3f);                                          // l'extrême aigu
    return db;
}
} // namespace aether
