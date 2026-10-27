#pragma once
// KOLV — deterministisk slump. Samma seed + samma takt = samma beslut, alltid.
// Inga allokeringar, säker i audio-tråden.

#include <cstdint>

namespace kolv
{

inline uint64_t mix64 (uint64_t x) noexcept
{
    // splitmix64-finalizer
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

inline uint64_t hashOf (uint64_t a, uint64_t b, uint64_t c = 0) noexcept
{
    return mix64 (mix64 (mix64 (a) ^ b) ^ c);
}

class Rng
{
public:
    explicit Rng (uint64_t seed = 1) noexcept : s (mix64 (seed) | 1ull) {}

    uint32_t next() noexcept
    {
        // xorshift64*
        s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
        return (uint32_t) ((s * 0x2545F4914F6CDD1Dull) >> 32);
    }

    float uni() noexcept { return (float) (next() >> 8) * (1.0f / 16777216.0f); }      // [0,1)
    float bi() noexcept  { return uni() * 2.0f - 1.0f; }                                 // [-1,1)
    int range (int lo, int hi) noexcept { return lo + (int) (next() % (uint32_t) (hi - lo + 1)); } // inklusive
    bool chance (float p) noexcept { return uni() < p; }

private:
    uint64_t s;
};

// Snabbt brus för DSP (xorshift32)
struct Noise
{
    uint32_t s = 0x1234567u;
    float operator()() noexcept
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (float) (int32_t) s * (1.0f / 2147483648.0f);
    }
};

} // namespace kolv
