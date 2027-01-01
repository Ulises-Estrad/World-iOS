// Differential test. The build creates scene_reference.inl from this checkout's
// freshly generated PPC routines. No game bytes are stored with this test.
#include <ppc_context.h>
#include <array>
#include <cstdlib>
#include <cstdio>
#include <random>
#include "scene_reference.inl"
#include "scene_kernels.inl"

namespace
{
constexpr size_t bytes = 65536;
using Image = std::array<uint8_t, bytes>;
alignas(64) Image input{}, actual{}, expected{};
std::mt19937 rng(7419);
PPCContext initial{}, candidate{}, reference{};

void check(void (*slow)(PPCContext&, uint8_t*), void (*fast)(PPCContext&, uint8_t*), int trial)
{
    actual = expected = input;
    candidate = reference = initial;
    reference.fpscr.setcsr(reference.fpscr.csr);
    slow(reference, expected.data());
    const auto oldMode = reference.fpscr.getcsr();
    candidate.fpscr.setcsr(candidate.fpscr.csr);
    fast(candidate, actual.data());
    const auto newMode = candidate.fpscr.getcsr();
    if (actual != expected || std::memcmp(&candidate, &reference, sizeof(PPCContext)) ||
        ((oldMode ^ newMode) & (PPCFPSCRRegister::FlushMask | PPCFPSCRRegister::RoundMask)))
    {
        std::fprintf(stderr, "mismatch at trial %d\n", trial);
        for (size_t i = 0; i < bytes; ++i)
            if (actual[i] != expected[i]) { std::fprintf(stderr,"byte %zu: %d vs %d\n", i,actual[i],expected[i]); break; }
        for (size_t i = 0; i < sizeof(PPCContext); ++i)
            if (reinterpret_cast<uint8_t*>(&candidate)[i] != reinterpret_cast<uint8_t*>(&reference)[i])
                { std::fprintf(stderr,"context byte %zu\n", i); break; }
        std::abort();
    }
}

void distance(int trial, unsigned n)
{
    auto* base = input.data();
    initial.r3.u64 = 128;
    initial.r4.u64 = 8192;
    initial.r5.u64 = n;
    initial.r6.u64 = 1024 + (trial % 16);
    initial.r7.u64 = 2048;
    initial.r8.u64 = trial % 3 ? 12288 : 8192;
    PPC_STORE_U32(128 + 12, 512);
    PPC_STORE_U32(512 + 100, 16384);
    const uint32_t edges[]{0,0x80000000,1,0x800001,0x3f800000,0x40000000,0x40800000,0x7f800000,0xff800000,0x7fc01234,0x7f7fffff,0xbf000000};
    for (unsigned i = 0; i < 4; ++i)
        PPC_STORE_U32(1024 + i*4, trial % 5 ? 0 : uint32_t(rng()));
    PPC_STORE_U32(2048, trial % 7 ? 0x3f800000u : edges[rng() % std::size(edges)]);
    PPC_STORE_U32(2052, trial % 11 ? 0x40800000u : edges[rng() % std::size(edges)]);
    for (unsigned i = 0; i < n; ++i)
    {
        PPC_STORE_U32(8192 + i * 4, (rng() % n) | (rng() & 0xf8000000u));
        for (unsigned k = 0; k < 4; ++k)
        {
            const auto x = (i % 9 == 0) ? (k == 0 ? 0x3f800000u : 0u) :
                (i % 5 == 0) ? (k == 2 ? 0x40000000u : 0u) :
                (trial % 2) ? edges[rng() % std::size(edges)] : uint32_t(rng());
            PPC_STORE_U32(16384 + i * 32 + 4 * k, x);
        }
    }
    check(__imp__sub_82B807A8, sub_82B807A8, trial);
}

void group(int trial, unsigned n)
{
    auto* base = input.data();
    initial.r3.u64 = 4096;
    initial.r4.u64 = 2048;
    initial.r5.u64 = 3072;
    PPC_STORE_U32(4096, n);
    for (unsigned j = 0; j < 4; ++j)
    {
        PPC_STORE_U32(2048 + j*4, (trial % 5 == 0 && j == 0) ? (8192 + 4 * (trial % 6)) : (24576 + 8192*j));
        PPC_STORE_U32(3072 + j*4, trial % 3 ? 0 : uint32_t(rng()));
    }
    for (unsigned i = 0; i < n; ++i)
    {
        PPC_STORE_U32(4100 + i*4, ((8192 + 32 * (rng() % n)) >> 5) | ((rng()%4) << 27));
        for (unsigned j = 0; j < 6; ++j)
            PPC_STORE_U32(8192 + 32*i + 4*j, uint32_t(rng()));
    }
    check(__imp__sub_82B7C318, sub_82B7C318, trial);
}
}

int main()
{
    auto saved = initial.fpscr.getcsr();
    for (int t = 0; t < 5000; ++t)
    {
        for (auto& c : input) c = uint8_t(t);
        auto* p = reinterpret_cast<uint8_t*>(&initial);
        for (size_t i = 0; i < sizeof initial; ++i) p[i] = uint8_t(rng());
        const auto mode = (saved & ~PPCFPSCRRegister::RoundMask) | PPCFPSCRRegister::GuestToHost[(t / 2) % 4];
        initial.fpscr.csr = t % 2 ? mode | PPCFPSCRRegister::FlushMask : mode & ~PPCFPSCRRegister::FlushMask;
        initial.r1.u64 = 65024 - (t % 17 == 0 ? 8 : 0);
        const unsigned n = (t % 9 < 4) ? t % 9 : rng() % 256;
        distance(t, n);
        group(t, n);
    }
    initial.fpscr.setcsr(saved);
    std::puts("scene kernels match 10000 guest calls");
}
