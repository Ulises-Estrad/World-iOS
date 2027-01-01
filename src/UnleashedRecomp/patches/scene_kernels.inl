#pragma once
// Frequently used instance-list routines in the day stages. Keep the guest
// list order, distance thresholds, precision and end-of-list markers intact.
#include <cstdint>
#include <cstring>

PPC_FUNC_IMPL(__imp__sub_82B807A8);
PPC_FUNC(sub_82B807A8)
{
    PPC_FUNC_PROLOGUE();
    const uint32_t count = ctx.r5.u32;
    if (count < 2 || (ctx.r1.u32 & 15) != 0)
        return __imp__sub_82B807A8(ctx, base);

    const uint32_t nearBits = PPC_LOAD_U32(ctx.r7.u32);
    const uint32_t farBits = PPC_LOAD_U32(ctx.r7.u32 + 4);
    if (nearBits >= 0x7f800000u || farBits >= 0x7f800000u)
        return __imp__sub_82B807A8(ctx, base);

    const uint32_t instances = PPC_LOAD_U32(PPC_LOAD_U32(ctx.r3.u32 + 12) + 100);
    const auto loadPosition = [&](uint32_t address) {
        const auto raw = simde_mm_load_si128(reinterpret_cast<const simde__m128i*>(base + (address & ~15u)));
        return simde_mm_castsi128_ps(simde_mm_shuffle_epi8(raw,
            simde_mm_loadu_si128(reinterpret_cast<const simde__m128i*>(VectorMaskL))));
    };
    const auto origin = loadPosition(ctx.r6.u32);
    // Keep VMX flush mode for the run instead of switching FPCR twice for
    // every instance. Positive IEEE floats sort like their unsigned bits.
    // The VMX dot uses the exact original lane mask and evaluation order.
    ctx.fpscr.enableFlushMode();
    for (uint32_t i = 0; i < count - 1; ++i)
    {
        const auto address = instances + (PPC_LOAD_U32(ctx.r4.u32 + i * 4) << 5);
        const auto delta = simde_mm_sub_ps(loadPosition(address), origin);
        const auto squared = simde_mm_dp_ps(delta, delta, 0xef);
        const uint32_t bits = uint32_t(simde_mm_cvtsi128_si32(simde_mm_castps_si128(squared))) & 0x7fffffff;
        // Unordered PPC comparisons choose group zero. Infinity still sorts last.
        const uint32_t group = bits > 0x7f800000u ? 0u : bits > farBits ? 2u : bits > nearBits ? 1u : 0u;
        PPC_STORE_U32(ctx.r8.u32 + i * 4, (group << 27) | (address >> 5));
    }
    // The last original iteration produces the exact guest register and
    // stack state. Advancing both pointers preserves r4's final difference.
    const uint64_t offset = uint64_t(count - 1) * 4;
    const auto destination = ctx.r8.u64;
    ctx.r4.u64 += offset;
    ctx.r8.u64 += offset;
    ctx.r5.u64 -= count - 1;
    __imp__sub_82B807A8(ctx, base);
    ctx.r8.u64 = destination;
}

PPC_FUNC_IMPL(__imp__sub_82B7C318);
PPC_FUNC(sub_82B7C318)
{
    PPC_FUNC_PROLOGUE();
    const auto count = PPC_LOAD_U32(ctx.r3.u32);
    if (count < 2)
        return __imp__sub_82B7C318(ctx, base);

    PPC_STORE_U64(ctx.r1.u32 - 16, 0);
    PPC_STORE_U64(ctx.r1.u32 - 8, 0);
    uint32_t source = 0, destination = 0, previous = 0;
    for (uint32_t i = 0; i < count; ++i)
    {
        const auto packed = PPC_LOAD_U32(ctx.r3.u32 + (i + 1) * 4);
        const auto slot = (packed >> 25) & 12u;
        source = packed << 5;
        destination = PPC_LOAD_U32(ctx.r4.u32 + slot);
        // These six big-endian words can move as bytes. Preserve ordered
        // forward copies even for overlapping source and destination.
        if (source - destination >= 24 && destination - source >= 24)
            std::memcpy(base + destination, base + source, 24);
        else
            for (uint32_t j = 0; j < 24; j += 4)
                PPC_STORE_U32(destination + j, PPC_LOAD_U32(source + j));
        PPC_STORE_U32(ctx.r4.u32 + slot, destination + 24);
        previous = PPC_LOAD_U32(ctx.r5.u32 + slot);
        PPC_STORE_U32(ctx.r5.u32 + slot, previous + 1);
    }
    ctx.r3.u64 = count - 1;
    ctx.r6.u64 = 0;
    ctx.r7.u64 = PPC_LOAD_U32(destination + 20);
    ctx.r8.u64 = uint64_t(destination) + 24;
    ctx.r9.u64 = uint64_t(source) + 24;
    ctx.r10.u64 = uint64_t(previous) + 1;
}
