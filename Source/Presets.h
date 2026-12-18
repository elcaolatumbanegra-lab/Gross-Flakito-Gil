#pragma once
// ============================================================================
//  FLAKITO TIME FX - biblioteca de presets (C++ puro, sin dependencias de JUCE)
//
//  TIME curve  : D(fase) = retardo de lectura, en fracciones del ciclo.
//                Velocidad de lectura = 1 - D'(fase)
//                  D = 0           -> audio en vivo (sin efecto)
//                  D' = 1          -> congelado
//                  D' = 0.5        -> media velocidad
//                  D' = 2          -> reversa
//                  D con saltos +S -> repeticion (stutter) de rebanadas de largo S
//  VOLUME curve: G(fase) = ganancia lineal 0..1 sobre un ciclo de N beats.
// ============================================================================
#include <algorithm>
#include <cmath>
#include <random>
#include <string>
#include <vector>

namespace flakito
{
constexpr int kCurveSize = 1024;

struct TimePreset   { std::string name; std::string group; std::vector<float> curve; };
struct VolumePreset { std::string name; float cycleBeats; std::vector<float> curve; };

// Opciones de sincronizacion del ciclo TIME, en beats (negras).
inline const std::vector<double>& syncBeatsTable()
{
    static const std::vector<double> t { 0.125, 0.25, 0.5, 1.0, 2.0, 4.0 };
    return t;
}

inline double frac (double x) { return x - std::floor (x); }

// Lectura con interpolacion lineal y salto circular.
inline float lookup (const std::vector<float>& c, double phase)
{
    const double x  = frac (phase) * kCurveSize;
    const int    i0 = std::min ((int) x, kCurveSize - 1);
    const int    i1 = (i0 + 1) % kCurveSize;
    const float  f  = (float) (x - i0);
    return c[(size_t) i0] + f * (c[(size_t) i1] - c[(size_t) i0]);
}

namespace detail
{
    template <typename Fn>
    std::vector<float> sample (Fn&& fn)
    {
        std::vector<float> v ((size_t) kCurveSize);
        for (int i = 0; i < kCurveSize; ++i)
            v[(size_t) i] = (float) fn ((double) i / (double) kCurveSize);
        return v;
    }

    // Patron de pasos: cada caracter '0'..'9' = ganancia 0..1
    inline double steps (const char* pattern, double p)
    {
        const int n   = (int) std::string (pattern).size();
        const int idx = std::min (n - 1, (int) (frac (p) * n));
        return (pattern[idx] - '0') / 9.0;
    }

    inline double gate (double p, double duty) { return frac (p) < duty ? 1.0 : 0.0; }

    // Presets "Complex" / "Chaos": generados de forma determinista (semilla fija)
    // combinando velocidades de lectura por paso, saltos al vivo y repeticiones.
    inline std::vector<float> generateTime (unsigned seed, int numSteps, bool chaos)
    {
        std::mt19937 rng (seed * 2654435761u + 12345u);

        std::vector<double> speeds;
        if (chaos) speeds = { 1.0, 0.5, 0.0, -1.0, -2.0, 0.25, 2.0 };
        else       speeds = { 1.0, 1.0, 0.5, 0.0, -1.0, 0.25 };

        std::uniform_int_distribution<int> pick (0, (int) speeds.size() - 1);
        std::uniform_real_distribution<double> u (0.0, 1.0);

        std::vector<float> out ((size_t) kCurveSize);
        const double dp = 1.0 / kCurveSize;
        double D = 0.0, speed = 1.0;
        int lastStep = -1;

        for (int i = 0; i < kCurveSize; ++i)
        {
            const int step = i * numSteps / kCurveSize;
            if (step != lastStep)
            {
                lastStep = step;
                speed = speeds[(size_t) pick (rng)];
                const double r = u (rng);
                if (r < (chaos ? 0.35 : 0.20))
                    D = 0.0;                                            // vuelve al audio en vivo
                else if (r < (chaos ? 0.70 : 0.40))
                    D += (1.0 / numSteps) * (1 + (int) (u (rng) * 3));  // salta atras: repite
            }
            D = std::clamp (D, 0.0, 1.9);
            out[(size_t) i] = (float) D;
            D += (1.0 - speed) * dp;
        }
        return out;
    }
}

inline const std::vector<TimePreset>& getTimePresets()
{
    static const std::vector<TimePreset> presets = []
    {
        using namespace detail;
        std::vector<TimePreset> v;

        v.push_back ({ "Empty",         "Basic", sample ([] (double)   { return 0.0; }) });
        v.push_back ({ "Half Speed",    "Basic", sample ([] (double p) { return 0.5 * p; }) });
        v.push_back ({ "Quarter Speed", "Basic", sample ([] (double p) { return 0.75 * p; }) });
        v.push_back ({ "Tape Stop",     "Basic", sample ([] (double p) { return 0.5 * p * p; }) });
        v.push_back ({ "Freeze",        "Basic", sample ([] (double p) { return p; }) });
        v.push_back ({ "Reverse",       "Basic", sample ([] (double p) { return 2.0 * p; }) });
        v.push_back ({ "Half Reverse",  "Basic", sample ([] (double p) { return 1.5 * p; }) });
        v.push_back ({ "Stutter 1/2",   "Basic", sample ([] (double p) { return 0.5    * std::floor (p / 0.5); }) });
        v.push_back ({ "Stutter 1/4",   "Basic", sample ([] (double p) { return 0.25   * std::floor (p / 0.25); }) });
        v.push_back ({ "Stutter 1/8",   "Basic", sample ([] (double p) { return 0.125  * std::floor (p / 0.125); }) });
        v.push_back ({ "Stutter 1/16",  "Basic", sample ([] (double p) { return 0.0625 * std::floor (p / 0.0625); }) });
        v.push_back ({ "Reverse Slices","Basic", sample ([] (double p) { return 2.0 * std::fmod (p, 0.25); }) });

        const int cSteps[12] = { 4, 8, 8, 4, 8, 16, 8, 4, 16, 8, 16, 8 };
        for (int i = 0; i < 12; ++i)
            v.push_back ({ "Complex " + std::to_string (i + 1), "Complex",
                           generateTime ((unsigned) (100 + i), cSteps[i], false) });

        const int kSteps[12] = { 8, 16, 16, 32, 16, 8, 32, 16, 32, 16, 8, 32 };
        for (int i = 0; i < 12; ++i)
            v.push_back ({ "Chaos " + std::to_string (i + 1), "Chaos",
                           generateTime ((unsigned) (900 + i), kSteps[i], true) });
        return v;
    }();
    return presets;
}

inline const std::vector<VolumePreset>& getVolumePresets()
{
    static const std::vector<VolumePreset> presets = []
    {
        using namespace detail;
        std::vector<VolumePreset> v;
        auto add = [&v] (const char* name, float beats, auto fn)
        {
            v.push_back ({ name, beats, sample (fn) });
        };

        add ("Empty",        1.0f,    [] (double)   { return 1.0; });
        add ("2 Beat Gate",  2.0f,    [] (double p) { return gate (p, 0.5); });
        add ("1 Beat Gate",  1.0f,    [] (double p) { return gate (p, 0.5); });
        add ("1/2 Bt Gate",  0.5f,    [] (double p) { return gate (p, 0.5); });
        add ("1/3 Bt Gate",  1.0f/3,  [] (double p) { return gate (p, 0.5); });
        add ("1/4 Bt Gate",  0.25f,   [] (double p) { return gate (p, 0.5); });
        add ("1/6 Bt Gate",  1.0f/6,  [] (double p) { return gate (p, 0.5); });
        add ("1/8 Bt Gate",  0.125f,  [] (double p) { return gate (p, 0.5); });

        add ("Trance Gt 1",  4.0f,    [] (double p) { return steps ("9099909990999099", p); });
        add ("Trance Gt 2",  4.0f,    [] (double p) { return steps ("9990909099909099", p); });
        add ("Trance Gt 3",  4.0f,    [] (double p) { return steps ("9009009090090090", p); });
        add ("Trance Gt 4",  4.0f,    [] (double p) { return steps ("9999000099990909", p); });

        add ("Saw Gate 1",   1.0f,    [] (double p) { return 1.0 - frac (p); });
        add ("Saw Gate 2",   0.5f,    [] (double p) { return 1.0 - frac (p); });
        add ("1st Step",     1.0f,    [] (double p) { return gate (p, 0.25); });
        add ("1st Stp Fade", 1.0f,    [] (double p) { return p < 0.25 ? 1.0 : std::max (0.0, 1.0 - (p - 0.25) / 0.75); });
        add ("2 Step Gate",  1.0f,    [] (double p) { return steps ("9090", p); });
        add ("Off Beat",     1.0f,    [] (double p) { return steps ("0099", p); });
        add ("1/4 Dynamic",  1.0f,    [] (double p) { return steps ("9474", p); });
        add ("1/4 Swing",    1.0f,    [] (double p) { return (p < 0.2 || (p >= 0.5 && p < 0.7)) ? 1.0 : 0.0; });
        add ("1/4 Gate Out", 4.0f,    [] (double p) { static const double w[4] = { 0.5, 0.4, 0.3, 0.15 };
                                                      return gate (p * 4.0, w[std::min (3, (int) (p * 4.0))]); });
        add ("1/4 Gate In",  4.0f,    [] (double p) { static const double w[4] = { 0.15, 0.3, 0.4, 0.5 };
                                                      return gate (p * 4.0, w[std::min (3, (int) (p * 4.0))]); });
        add ("Spd Up Gate",  4.0f,    [] (double p) { return gate (8.0 * p * p, 0.5); });
        add ("Slw Dn Gate",  4.0f,    [] (double p) { const double q = 1.0 - p; return gate (8.0 * (1.0 - q * q), 0.5); });
        add ("End Fade",     4.0f,    [] (double p) { return p < 0.75 ? 1.0 : 1.0 - (p - 0.75) / 0.25; });
        add ("End Gate",     4.0f,    [] (double p) { return p < 0.75 ? 1.0 : gate (8.0 * p, 0.5); });
        add ("Tremelo Slw",  1.0f,    [] (double p) { return 0.5 + 0.5 * std::cos (6.283185307179586 * p); });
        add ("Tremelo Fst",  0.25f,   [] (double p) { return 0.5 + 0.5 * std::cos (6.283185307179586 * p); });
        add ("Sidechain",    1.0f,    [] (double p) { return 1.0 - std::exp (-5.0 * p); });
        add ("Drum Loop",    4.0f,    [] (double p) { return steps ("9050905290509250", p); });
        add ("Copter",       0.125f,  [] (double p) { const double c = 0.5 + 0.5 * std::cos (6.283185307179586 * p); return c * c; });
        add ("AM",           0.0625f, [] (double p) { return 0.5 + 0.5 * std::cos (6.283185307179586 * p); });
        add ("Fade In",      4.0f,    [] (double p) { return p; });
        add ("Fade Out",     4.0f,    [] (double p) { return 1.0 - p; });
        add ("Fade Out In",  4.0f,    [] (double p) { return std::fabs (1.0 - 2.0 * p); });
        add ("Mute",         1.0f,    [] (double)   { return 0.0; });
        return v;
    }();
    return presets;
}
} // namespace flakito
