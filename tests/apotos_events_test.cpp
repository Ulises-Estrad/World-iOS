#include "apotos_events.h"
#include <cassert>
#include <chrono>
#include <cstdio>
#include <initializer_list>

int main()
{
    using namespace ApotosEvents;
    for (auto s : {"ActD_MykonosAct1", "ActD_MykonosAct2", "ActD_MykonosAct5",
                   "ActD_SubMykonos_01", "ActD_SubMykonos_02", "ActD_SubMykonos_04",
                   "ActD_SubMykonos_05"})
    {
        assert(Course(s, "none"));
        assert(!Course(s, "Fleet"));
    }
    for (auto s : {"", "unknown", "ActD_MykonosAct50", "ActD_SubMykonos_03",
                   "BossFinalDarkGaia", "BossSuperTitan", "ActD_EggmanLandAct1"})
        assert(!Course(s, "none"));
    for (unsigned i = 0; i < 32; ++i)
        assert(Active(i & 1, i & 2, i & 4, i & 8, i & 16) == (i == 17));

#if defined(__APPLE__)
    // Exercise the native wait on the Mac host, including an input source
    // ready before the wait and an idle source that must time out.
    unsigned calls = 0;
    CFRunLoopSourceContext context{};
    context.info = &calls;
    context.perform = [](void* p) { ++*static_cast<unsigned*>(p); };
    auto loop = CFRunLoopGetCurrent();
    auto source = CFRunLoopSourceCreate(nullptr, 0, &context);
    assert(source);
    CFRunLoopAddSource(loop, source, kCFRunLoopDefaultMode);
    CFRunLoopSourceSignal(source);
    for (int i = 0; i < 8 && !calls; ++i) assert(Wait());
    assert(calls == 1);
    const auto start = std::chrono::steady_clock::now();
    for (unsigned i = 0; i < 30; ++i) assert(Wait());
    assert(calls == 1);
    std::printf("Native source delivered, 30 idle waits in %.2f ms\n",
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
    CFRunLoopRemoveSource(loop, source, kCFRunLoopDefaultMode);
    CFRelease(source);
#endif
}
