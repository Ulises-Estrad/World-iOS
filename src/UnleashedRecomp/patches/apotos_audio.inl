#pragma once
#ifdef UNLEASHED_RECOMP_IOS
#include <cpu/guest_stack_var.h>
#include <kernel/function.h>
#include <gpu/performance_experiments.h>
#include "apotos_audio.h"

namespace ApotosAudio
{
inline thread_local Retirement pass;
inline std::atomic<uint64_t> requested{}, deferrals{}, latestNs{}, peakNs{};

inline void Begin()
{
    using namespace IOSPerformance;
    const auto epoch = GetStageEpoch();
    pass.Begin(apotosCourse.load(std::memory_order_acquire) && !IsLoading() &&
        !IsPaused() && !IsSuspended(), epoch);
}

inline void End()
{
    pass.enabled = false;
    if (pass.requested)
        requested.fetch_add(pass.requested, std::memory_order_relaxed);
    if (auto count = pass.batches[pass.index].count)
        deferrals.fetch_add(count, std::memory_order_relaxed);
    latestNs.store(pass.releaseNs, std::memory_order_relaxed);
    auto old = peakNs.load(std::memory_order_relaxed);
    while (old < pass.releaseNs &&
        !peakNs.compare_exchange_weak(old, pass.releaseNs, std::memory_order_relaxed)) {}
}
}

// Measure the time still spent draining players on the update thread, including
// any fallback to native synchronous release. No logging in the mixer.
PPC_FUNC_IMPL(__imp__sub_83148E40);
PPC_FUNC(sub_83148E40)
{
    if (!ApotosAudio::pass.enabled)
        return __imp__sub_83148E40(ctx, base);
    using namespace std::chrono;
    const auto start = steady_clock::now();
    __imp__sub_83148E40(ctx, base);
    ApotosAudio::pass.releaseNs += duration_cast<nanoseconds>(steady_clock::now() - start).count();
}

PPC_EXTERN_FUNC(sub_83147D88);
bool ApotosVoiceStopMidAsmHook(PPCRegister& entry)
{
    if (!ApotosAudio::pass.enabled) return false;
    uint8_t* base = g_memory.base;
    return ApotosAudio::pass.Defer(entry.u32, IOSPerformance::GetStageEpoch(),
        [base](uint32_t address) { return PPC_LOAD_U32(address); },
        [](uint32_t voice) {
            // Same immediate stop as 82E5AB10. Leave all unbinding, destruction
            // and reference-count changes to the original manager code.
            guest_stack_var<be<uint32_t>> status;
            GuestToHostFunction<void>(sub_83147D88, voice, 1u, status.get());
            return status.get()->get() == 0;
        });
}
#else
bool ApotosVoiceStopMidAsmHook(PPCRegister&) { return false; }
#endif
