#pragma once
#include "Engine.h"

namespace tn
{
// Key detection over Major / Natural Minor / Chromatic (scale indices 0, 1, 2 in tn::scales).
// Fed one pitch class per stable 5 ms analysis frame, so silence never erases what was heard.
// A slow memory (about 8 s of singing) keeps the key steady; a window of the last 1.8 s
// notices a key change and replaces the slow memory straight away.
class KeyDetector
{
public:
    struct Result { int key = 0, scale = 2; };

    void reset()
    {
        slow.fill (0); recent.fill (0); ring.fill (0);
        current = {}; locked = false; frames = ticks = changeCount = refineCount = 0; lastPc = -1; run = 0;
    }

    void add (int pc)
    {
        run = pc == lastPc ? run + 1 : 0; lastPc = pc;
        const float w = run < 100 ? 1.f : 0.2f;             // one long note must not decide the key
        for (auto& c : slow) c *= 0.999375f;
        slow[(size_t) pc] += w;
        auto& old = ring[(size_t) (frames % (int) ring.size())];  // exact window: old notes drop out completely
        if (frames >= (int) ring.size()) recent[(size_t) old] = juce::jmax (0.f, recent[(size_t) old] - 1.f);
        old = pc; recent[(size_t) pc] += 1.f;
        ++frames;
        if (++ticks >= 20) { ticks = 0; evaluate(); }
    }

    Result get() const { return locked ? current : Result {}; }
    bool isLocked() const { return locked; }

private:
    using Chroma = std::array<float, 12>;
    struct Match { Result r; float score = -2.f; };

    static int mask (Result r) { return scales[r.scale].mask; }
    static bool has (Result r, int pc) { return inScale (pc, r.key, mask (r)); }

    static float inside (const Chroma& c, Result r)
    {
        float in = 0, all = 1.0e-9f;
        for (int i = 0; i < 12; ++i) { all += c[(size_t) i]; if (has (r, i)) in += c[(size_t) i]; }
        return in / all;
    }
    static int distinct (const Chroma& c)
    {
        float all = 0; for (auto v : c) all += v;
        int n = 0; for (auto v : c) if (v > 0.04f * all) ++n;
        return n;
    }
    static float correlate (const Chroma& c, Result r)       // Krumhansl-Kessler key profiles
    {
        static const float prof[2][12] = {
            { 6.35f,2.23f,3.48f,2.33f,4.38f,4.09f,2.52f,5.19f,2.39f,3.66f,2.29f,2.88f },
            { 6.33f,2.68f,3.52f,5.38f,2.60f,3.53f,2.54f,4.75f,3.98f,2.69f,3.34f,3.17f } };
        const float* p = prof[r.scale];
        float mx = 0, my = 0, xy = 0, xx = 0, yy = 0;
        for (int i = 0; i < 12; ++i) { mx += c[(size_t) i] / 12.f; my += p[i] / 12.f; }
        for (int i = 0; i < 12; ++i)
        {
            const float x = c[(size_t) ((i + r.key) % 12)] - mx, y = p[i] - my;
            xy += x * y; xx += x * x; yy += y * y;
        }
        return xy / std::sqrt (xx * yy + 1.0e-9f);
    }
    static Match best (const Chroma& c)
    {
        Match m;
        for (int s = 0; s < 2; ++s)
            for (int k = 0; k < 12; ++k)
                if (const float r = correlate (c, { k, s }); r > m.score) m = { { k, s }, r };
        return m;
    }

    void evaluate()
    {
        const auto s = best (slow);
        if (! locked)
        {
            if (frames >= 160 && distinct (slow) >= 4 && s.score > 0.55f) { current = s.r; locked = true; }
            return;
        }

        // 1. Key change: recent notes no longer fit, and another key explains them.
        if (current.scale != 2 && inside (recent, current) < 0.85f && distinct (recent) >= 3)
        {
            Match m;
            for (int sc = 0; sc < 2; ++sc)
                for (int k = 0; k < 12; ++k)
                {
                    const Result r { k, sc };
                    if (mask (r) == 0 || inside (recent, r) < 0.95f) continue;
                    int moved = 0;                           // prefer the nearest key
                    for (int i = 0; i < 12; ++i) moved += has (r, i) != has (current, i);
                    if (const float v = correlate (recent, r) - 0.04f * (float) moved; v > m.score) m = { r, v };
                }
            if (m.score > -2.f && ++changeCount >= 3)        // held for 0.3 s
            { current = m.r; slow = recent; changeCount = refineCount = 0; }
            return;
        }
        changeCount = 0;

        // 2. Slow refinement, with a clear margin so the key does not flicker.
        const bool better = s.r.scale != current.scale || s.r.key != current.key;
        const float margin = current.scale == 2 ? 0.f : s.score - correlate (slow, current);
        if (better && s.score > 0.55f && (current.scale == 2
              || (margin > 0.08f && inside (slow, s.r) > inside (slow, current) + 0.02f)
              || margin > 0.2f))                             // e.g. relative major / minor
        { if (++refineCount >= 8) { current = s.r; refineCount = 0; } }
        else refineCount = 0;

        // 3. Nothing fits for a while: treat it as chromatic.
        if (s.score < 0.4f && distinct (slow) >= 8) current.scale = 2;
    }

    Chroma slow {}, recent {};
    std::array<int, 360> ring {};
    Result current;
    bool locked = false;
    int frames = 0, ticks = 0, changeCount = 0, refineCount = 0, lastPc = -1, run = 0;
};

// One-shot "Listen": gathers every stable note without forgetting, then decides once.
struct KeyListener
{
    std::array<float, 12> hist {};
    int frames = 0;
    void reset() { hist.fill (0); frames = 0; }
    void add (int pc) { hist[(size_t) pc] += 1.f; ++frames; }

    bool decide (KeyDetector::Result& out, float& score) const     // false: not enough was heard
    {
        float all = 0; for (auto v : hist) all += v;
        int n = 0; for (auto v : hist) if (v > 0.03f * all) ++n;
        if (frames < 200 || n < 3) return false;
        static const float prof[2][12] = {
            { 6.35f,2.23f,3.48f,2.33f,4.38f,4.09f,2.52f,5.19f,2.39f,3.66f,2.29f,2.88f },
            { 6.33f,2.68f,3.52f,5.38f,2.60f,3.53f,2.54f,4.75f,3.98f,2.69f,3.34f,3.17f } };
        score = -2;
        for (int s = 0; s < 2; ++s)
            for (int k = 0; k < 12; ++k)
            {
                float xy = 0, xx = 0, yy = 0, my = 0;
                for (int i = 0; i < 12; ++i) my += prof[s][i] / 12.f;
                for (int i = 0; i < 12; ++i)
                {
                    const float x = hist[(size_t) ((i + k) % 12)] - all / 12.f, y = prof[s][i] - my;
                    xy += x * y; xx += x * x; yy += y * y;
                }
                const float r = xy / std::sqrt (xx * yy + 1.0e-9f);
                if (r > score) { score = r; out = { k, s }; }
            }
        if (score < 0.45f) out.scale = 2;
        return true;
    }
};
}
