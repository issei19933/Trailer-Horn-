// =============================================================================
//  TRAILER HORN — moteur DSP (indépendant de JUCE)
//  Cuivre de trailer type "BRAAM" : unisson de dents de scie, sub propre,
//  growl, puis chaîne de distorsion suréchantillonnée 4x (tube + fuzz + fold).
// =============================================================================
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace horn
{
constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 2.0f * kPi;

inline float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }
inline float clampf (float x, float a, float b) { return std::min (std::max (x, a), b); }
inline float lerp (float a, float b, float t) { return a + (b - a) * t; }

// -----------------------------------------------------------------------------
struct Params
{
    float drive      = 0.70f; // gain d'entrée de la distorsion (0..1 -> 0..42 dB)
    float saturation = 0.65f; // saturation lampe asymétrique
    float dirt       = 0.55f; // fuzz + repli d'onde + octave redressée = "sale"
    float fat        = 0.75f; // nombre/désaccord des voix d'unisson
    float sub        = 0.60f; // sub-octave propre (en parallèle de la distorsion)
    float growl      = 0.45f; // flatterzunge / rugissement
    float brightness = 0.55f; // ouverture du filtre cuivre
    float bend       = 0.50f; // montée de hauteur à l'attaque (le "blat")
    float attack     = 0.35f; // 0..1 -> 5..600 ms
    float release    = 0.35f; // 0..1 -> 50 ms..4 s
    float width      = 0.70f; // largeur stéréo
    float output     = 0.70f; // 0..1 -> -24..+6 dB
};

// -----------------------------------------------------------------------------
class Rng
{
public:
    explicit Rng (uint32_t s = 0x12345678u) : state (s ? s : 1u) {}
    float next() // [-1, 1)
    {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        return (float) (state & 0xffffff) / 8388608.0f - 1.0f;
    }
private:
    uint32_t state;
};

// Filtre d'état variable TPT (Zavalishin) -------------------------------------
struct SVF
{
    float ic1 = 0, ic2 = 0;
    void reset() { ic1 = ic2 = 0; }
    inline void process (float x, float g, float k, float& lp, float& bp, float& hp)
    {
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
};

inline float svfG (float fc, float fs) { return std::tan (kPi * clampf (fc, 10.0f, fs * 0.45f) / fs); }

// Biquad RBJ (pour l'égalisation post-distorsion) ----------------------------
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0; }
    inline float process (float x)
    {
        float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void set (float nb0, float nb1, float nb2, float na0, float na1, float na2)
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0;
    }
    void lowpass (float fs, float f, float q)
    {
        float w = kTwoPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass (float fs, float f, float q)
    {
        float w = kTwoPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void peak (float fs, float f, float q, float db)
    {
        float A = std::pow (10.0f, db / 40.0f), w = kTwoPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lowShelf (float fs, float f, float db)
    {
        float A = std::pow (10.0f, db / 40.0f), w = kTwoPi * f / fs, c = std::cos (w), s = std::sin (w);
        float al = s / 2 * std::sqrt (2.0f), sa = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
             (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
    }
};

// Suréchantillonneur polyphase 4x (sinc fenêtré Blackman) ---------------------
class Oversampler4x
{
public:
    static constexpr int L = 4;
    static constexpr int TapsPerPhase = 24;
    static constexpr int N = L * TapsPerPhase;

    Oversampler4x()
    {
        const float fc = 0.5f / L * 0.90f; // coupure normalisée (marge anti-repliement)
        float sum = 0;
        for (int i = 0; i < N; ++i)
        {
            float m = i - (N - 1) * 0.5f;
            float sinc = (std::fabs (m) < 1e-6f) ? 2 * fc : std::sin (kTwoPi * fc * m) / (kPi * m);
            float w = 0.42f - 0.5f * std::cos (kTwoPi * i / (N - 1)) + 0.08f * std::cos (2 * kTwoPi * i / (N - 1));
            h[i] = sinc * w;
            sum += h[i];
        }
        for (auto& v : h) v /= sum;
        for (int p = 0; p < L; ++p)
            for (int k = 0; k < TapsPerPhase; ++k) hp[p][k] = h[k * L + p] * L;
        reset();
    }
    void reset()
    {
        upHist.fill (0); downHist.fill (0); upPos = 0; downPos = 0;
    }
    // 1 échantillon -> 4 échantillons (historique doublé : pas de modulo dans la boucle)
    inline void up (float x, float* out)
    {
        upPos = (upPos == 0 ? TapsPerPhase : upPos) - 1;
        upHist[upPos] = upHist[upPos + TapsPerPhase] = x;
        const float* hist = upHist.data() + upPos;
        for (int p = 0; p < L; ++p)
        {
            float acc = 0;
            for (int k = 0; k < TapsPerPhase; ++k) acc += hp[p][k] * hist[k];
            out[p] = acc;
        }
    }
    // 4 échantillons -> 1 échantillon
    inline float down (const float* in)
    {
        for (int p = 0; p < L; ++p)
        {
            downPos = (downPos == 0 ? N : downPos) - 1;
            downHist[downPos] = downHist[downPos + N] = in[p];
        }
        const float* hist = downHist.data() + downPos;
        float acc = 0;
        for (int k = 0; k < N; ++k) acc += h[k] * hist[k];
        return acc;
    }
private:
    std::array<float, N> h {};
    float hp[L][TapsPerPhase] {};
    std::array<float, 2 * TapsPerPhase> upHist {};
    std::array<float, 2 * N> downHist {};
    int upPos = 0, downPos = 0;
};

// -----------------------------------------------------------------------------
inline float polyBlep (float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

// Voix -----------------------------------------------------------------------
class Voice
{
public:
    static constexpr int MaxUnison = 9;

    void prepare (float sampleRate, uint32_t seed) { fs = sampleRate; rng = Rng (seed); }

    void start (int midiNote, float vel, uint64_t stamp)
    {
        note = midiNote; velocity = vel; age = stamp;
        baseHz = 440.0f * std::pow (2.0f, (midiNote - 69) / 12.0f);
        active = true; releasing = false;
        if (ampEnv < 0.001f) // départ à froid : phases aléatoires, filtres à zéro
        {
            for (auto& ph : phase) ph = 0.5f * (rng.next() + 1.0f);
            subPhase = 0; fL.reset(); fR.reset(); f2L.reset(); f2R.reset(); breath.reset();
        }
        t = 0; filtEnv = 0; atkPhase = true;
        growlRate = 28.0f + 10.0f * rng.next();
    }
    void stop() { releasing = true; }
    bool isActive() const { return active; }

    int note = -1;
    uint64_t age = 0;
    bool releasing = false;

    // Ajoute la voix dans les bus "horn" (à distordre) et "sub" (propre)
    void render (const Params& p, float pitchBendSemis, float modWheel,
                 float* hornL, float* hornR, float* subBus, int n)
    {
        const float attackS  = 0.005f * std::pow (120.0f, p.attack);   // 5 ms .. 600 ms
        const float releaseS = 0.05f  * std::pow (80.0f,  p.release);  // 50 ms .. 4 s
        const float aCoef = 1.0f - std::exp (-1.0f / (attackS * fs * 0.35f));
        const float rCoef = 1.0f - std::exp (-1.0f / (releaseS * fs * 0.3f));
        const float sustain = 0.82f;
        const float decayCoef = 1.0f - std::exp (-1.0f / (0.9f * fs));

        const int unison = 3 + (int) std::lround (p.fat * 6.0f);       // 3..9 voix
        const float detuneCents = 4.0f + p.fat * 26.0f;
        const float growl = clampf (p.growl + modWheel * 0.6f, 0.0f, 1.0f);
        const float bright = p.brightness * (0.55f + 0.45f * velocity);

        std::array<float, MaxUnison> ratio {}, panL {}, panR {};
        for (int u = 0; u < unison; ++u)
        {
            const float pos = unison > 1 ? (float) u / (unison - 1) * 2.0f - 1.0f : 0.0f; // -1..1
            ratio[u] = std::pow (2.0f, pos * detuneCents / 1200.0f);
            const float pan = 0.5f + 0.5f * pos * p.width;
            panL[u] = std::sqrt (1.0f - pan); panR[u] = std::sqrt (pan);
        }

        for (int i = 0; i < n; ++i)
        {
            // --- enveloppe d'amplitude
            if (! releasing)
            {
                if (atkPhase) { ampEnv += aCoef * (1.08f - ampEnv); if (ampEnv >= 1.0f) { ampEnv = 1.0f; atkPhase = false; } }
                else ampEnv += decayCoef * (sustain - ampEnv);
            }
            else
            {
                ampEnv -= rCoef * ampEnv;
                if (ampEnv < 0.0002f) { active = false; ampEnv = 0; atkPhase = true; note = -1; return; }
            }

            // --- enveloppe de filtre : ouverture brutale puis retombée = attaque cuivrée
            const float fAtk = std::min (attackS * 0.8f, 0.25f);
            if (t < fAtk) filtEnv = t / fAtk;
            else filtEnv = 0.45f + 0.55f * std::exp (-(t - fAtk) / 0.35f);
            if (releasing) filtEnv *= ampEnv;

            // --- "blat" : la hauteur part en dessous et remonte
            const float bendSemis = -p.bend * 2.5f * std::exp (-t / (0.045f + attackS * 0.4f));
            const float drift = 0.06f * std::sin (kTwoPi * 0.31f * t + note) + 0.04f * rng.next() * growl;

            // --- growl : modulation rapide irrégulière
            growlPhase += growlRate / fs; if (growlPhase >= 1) growlPhase -= 1;
            const float g = std::sin (kTwoPi * growlPhase) + 0.35f * rng.next();
            const float growlAmp = 1.0f - growl * 0.45f * (0.5f + 0.5f * g);

            const float hz = baseHz * std::pow (2.0f, (bendSemis + drift + pitchBendSemis) / 12.0f);

            // --- unisson de dents de scie anti-repliées
            float sL = 0, sR = 0;
            for (int u = 0; u < unison; ++u)
            {
                const float dt = hz * ratio[u] / fs;
                phase[u] += dt; if (phase[u] >= 1.0f) phase[u] -= 1.0f;
                const float saw = 2.0f * phase[u] - 1.0f - polyBlep (phase[u], dt);
                sL += saw * panL[u];
                sR += saw * panR[u];
            }
            const float norm = 1.6f / std::sqrt ((float) unison);
            sL *= norm; sR *= norm;

            // --- souffle filtré (texture de cuivre)
            float blp, bbp, bhp;
            breath.process (rng.next(), svfG (hz * 3.0f, fs), 1.2f, blp, bbp, bhp);
            const float breathAmt = (0.10f + 0.35f * growl) * (0.4f + 0.6f * filtEnv);
            sL += bbp * breathAmt; sR += bbp * breathAmt;

            // --- filtre cuivre : 24 dB/oct résonnant, suit la hauteur et l'enveloppe
            const float cutoff = hz * (1.2f + 2.0f * bright)
                               * std::pow (2.0f, filtEnv * (1.5f + 4.5f * bright) + growl * 1.2f * g * 0.5f);
            const float gc = svfG (cutoff, fs);
            const float k = 1.25f;
            float lp, bp, hp, lp2;
            fL.process (sL, gc, k, lp, bp, hp);  f2L.process (lp, gc, 1.6f, lp2, bp, hp);  sL = lp2;
            fR.process (sR, gc, k, lp, bp, hp);  f2R.process (lp, gc, 1.6f, lp2, bp, hp);  sR = lp2;

            const float a = ampEnv * growlAmp * (0.55f + 0.45f * velocity);
            hornL[i] += sL * a;
            hornR[i] += sR * a;

            // --- sub une octave en dessous (sinus + un peu de triangle)
            subPhase += hz * 0.5f / fs; if (subPhase >= 1) subPhase -= 1;
            const float tri = 4.0f * std::fabs (subPhase - 0.5f) - 1.0f;
            subBus[i] += (std::sin (kTwoPi * subPhase) * 0.8f + tri * 0.2f) * ampEnv * (0.6f + 0.4f * velocity);

            t += 1.0f / fs;
        }
    }

private:
    float fs = 48000;
    Rng rng;
    std::array<float, MaxUnison> phase {};
    float subPhase = 0, growlPhase = 0, growlRate = 30;
    SVF fL, fR, f2L, f2R, breath;
    float baseHz = 110, velocity = 1, ampEnv = 0, filtEnv = 0, t = 0;
    bool active = false, atkPhase = true;
};

// Moteur ---------------------------------------------------------------------
class Engine
{
public:
    static constexpr int NumVoices = 10;

    void prepare (float sampleRate, int maxBlock)
    {
        fs = sampleRate;
        for (int v = 0; v < NumVoices; ++v) voices[v].prepare (fs, 0x9e3779b9u * (v + 1));
        hornL.assign (maxBlock, 0); hornR.assign (maxBlock, 0); subBus.assign (maxBlock, 0);
        for (auto& o : os) o.reset();
        for (int c = 0; c < 2; ++c)
        {
            preHP[c].highpass (fs * 4, 90.0f, 0.7f);      // la distorsion ne mange pas le bas (le sub s'en charge)
            body[c].peak (fs * 4, 650.0f, 0.8f, 5.0f);    // "corps" de cuivre avant saturation
            tone[c].lowpass (fs, 7500.0f, 0.6f);          // retire le grésillement aigu
            tone2[c].lowpass (fs, 9500.0f, 0.55f);
            bite[c].peak (fs, 1400.0f, 1.0f, 3.5f);       // mordant
            mud[c].peak (fs, 320.0f, 1.0f, -3.0f);        // nettoie la bouillie
            lowCut[c].highpass (fs, 28.0f, 0.7f);
            dcL[c] = 0; dcX[c] = 0;
        }
        subLP.lowpass (fs, 140.0f, 0.7f);
        subShelf.lowShelf (fs, 70.0f, 3.0f);
        compEnv = 0;
    }

    void noteOn (int note, float velocity)
    {
        // même note déjà jouée : on la relance
        for (auto& v : voices) if (v.isActive() && v.note == note) { v.start (note, velocity, ++counter); return; }
        Voice* target = nullptr;
        for (auto& v : voices) if (! v.isActive()) { target = &v; break; }
        if (! target) // vol de voix : priorité aux voix relâchées, puis la plus ancienne
        {
            for (auto& v : voices) if (v.releasing && (! target || v.age < target->age)) target = &v;
            if (! target) for (auto& v : voices) if (! target || v.age < target->age) target = &v;
        }
        target->start (note, velocity, ++counter);
    }
    void noteOff (int note) { for (auto& v : voices) if (v.isActive() && v.note == note && ! v.releasing) v.stop(); }
    void allNotesOff() { for (auto& v : voices) if (v.isActive()) v.stop(); }
    void setPitchBend (float semis) { pitchBend = semis; }
    void setModWheel (float m) { modWheel = m; }

    void render (const Params& p, float* outL, float* outR, int n)
    {
        std::fill (hornL.begin(), hornL.begin() + n, 0.0f);
        std::fill (hornR.begin(), hornR.begin() + n, 0.0f);
        std::fill (subBus.begin(), subBus.begin() + n, 0.0f);
        for (auto& v : voices)
            if (v.isActive()) v.render (p, pitchBend, modWheel, hornL.data(), hornR.data(), subBus.data(), n);

        const float preGain = dbToGain (6.0f + p.drive * 36.0f);
        const float sat = p.saturation, dirt = p.dirt;
        const float bias = 0.15f + 0.35f * sat;
        const float fuzzGain = 1.0f + dirt * 9.0f;
        const float foldAmt = dirt * dirt * 0.55f;
        const float rectAmt = dirt * 0.35f;
        const float outGain = dbToGain (-24.0f + p.output * 30.0f);
        // compensation : plus de drive ≠ beaucoup plus fort
        const float makeup = dbToGain (-p.drive * 6.0f - dirt * 1.5f);
        const float subGain = p.sub * 1.1f;

        for (int i = 0; i < n; ++i)
        {
            float wet[2];
            const float in[2] = { hornL[i], hornR[i] };
            for (int c = 0; c < 2; ++c)
            {
                float up[Oversampler4x::L];
                os[c].up (in[c], up);
                for (int k = 0; k < Oversampler4x::L; ++k)
                {
                    float x = preHP[c].process (up[k]);
                    x = body[c].process (x) * preGain;

                    // 1) lampe asymétrique (harmoniques paires, chaleur)
                    float tube = std::tanh (x + bias) - std::tanh (bias);
                    x = lerp (x / (1.0f + std::fabs (x)), tube, 0.4f + 0.6f * sat);

                    // 2) fuzz dur + repli d'onde + octave redressée (le "sale")
                    float y = x * fuzzGain;
                    float hard = clampf (y, -1.0f, 1.0f);
                    float fold = std::sin (y * 1.3f);
                    float rect = std::fabs (std::tanh (y)) * 2.0f - 0.9f;
                    float d = lerp (hard, fold, foldAmt);
                    d = lerp (d, rect, rectAmt);
                    // 3) dernier écrêtage doux pour souder le tout
                    up[k] = std::tanh (lerp (x, d, 0.35f + 0.65f * dirt) * 1.4f);
                }
                float s = os[c].down (up);
                // DC blocker (l'asymétrie crée du continu)
                float dc = s - dcX[c] + 0.995f * dcL[c]; dcX[c] = s; dcL[c] = dc; s = dc;
                s = tone2[c].process (tone[c].process (s));
                s = bite[c].process (mud[c].process (s));
                wet[c] = s * makeup;
            }

            // sub propre, légèrement saturé pour rester audible sur petites enceintes
            float sb = subShelf.process (subLP.process (subBus[i]));
            sb = std::tanh (sb * 1.6f) * subGain;

            float L = lowCut[0].process (wet[0] * 1.6f + sb);
            float R = lowCut[1].process (wet[1] * 1.6f + sb);

            // compresseur "glue" + limiteur doux
            const float lvl = std::max (std::fabs (L), std::fabs (R));
            const float cc = lvl > compEnv ? 0.02f : 0.0004f;
            compEnv += cc * (lvl - compEnv);
            const float over = std::max (0.0f, compEnv - 0.5f);
            const float gr = 1.0f / (1.0f + over * 1.5f);
            L = std::tanh (L * gr * 1.1f) * outGain;
            R = std::tanh (R * gr * 1.1f) * outGain;

            outL[i] = L; outR[i] = R;
        }
    }

private:
    float fs = 48000;
    std::array<Voice, NumVoices> voices;
    std::vector<float> hornL, hornR, subBus;
    Oversampler4x os[2];
    Biquad preHP[2], body[2], tone[2], tone2[2], bite[2], mud[2], lowCut[2], subLP, subShelf;
    float dcL[2] {}, dcX[2] {};
    float compEnv = 0, pitchBend = 0, modWheel = 0;
    uint64_t counter = 0;
};
} // namespace horn
