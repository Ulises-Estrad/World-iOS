#pragma once
#include <cstdint>

// The sound manager owns a reference until its own erase path runs. A stop
// request is asynchronous. Let the mixer service it before the manager calls
// the synchronous destructor. Never hold a guest reference or edit the list.
namespace ApotosAudio
{
struct Retirement
{
    static constexpr unsigned Capacity = 32;
    static constexpr unsigned MaxUpdates = 2;
    struct Entry { uint64_t key; unsigned age; };
    struct Batch
    {
        Entry entries[Capacity];
        unsigned count = 0;
    };
    Batch batches[2]{};
    unsigned index = 0;
    uint64_t epoch = 0;
    bool enabled = false;
    uint64_t releaseNs = 0;
    unsigned requested = 0;

    void Begin(bool active, uint64_t stageEpoch)
    {
        if (!active || stageEpoch != epoch)
            batches[index].count = 0;
        epoch = stageEpoch;
        enabled = active;
        index ^= 1;
        batches[index].count = 0;
        requested = 0;
        releaseNs = 0;
    }

    // Invoked only after 82E59290 has checked the last reference. Validate
    // both the wrapper's release method and the concrete player type before
    // reading the stream state. Keys from a previous update only limit delay.
    template<class Load, class Stop>
    bool Defer(uint32_t node, uint64_t currentEpoch, Load load, Stop stop)
    {
        auto& current = batches[index];
        if (!enabled || epoch != currentEpoch || current.count == Capacity || !node)
            return false;
        const auto owner = load(node);
        if (!owner || load(load(owner) + 4) != 0x82E5AB10u)
            return false;
        const auto voice = load(owner + 12);
        if (!voice || load(voice) != 0x82194C78u)
            return false;
        const auto state = load(voice + 1896);
        const auto pending = load(voice + 1916);
        if ((state != 1 && state != 2) || pending > 1 || load(voice + 1932) ||
            (!load(voice + 1924) && !load(voice + 1928)))
            return false;

        const uint64_t key = (uint64_t(owner) << 32) | voice;
        const auto& previous = batches[index ^ 1];
        unsigned age = 1;
        for (unsigned i = 0; i < previous.count; ++i)
            if (previous.entries[i].key == key)
                age = previous.entries[i].age + 1;
        if (age > MaxUpdates)
            return false;
        // A soft stop (mode 0) also sets the pending flag but can leave a
        // stream fading. On the first visit always issue the same mode 1
        // request as the native release, even if a soft stop preceded it.
        if (age == 1 || !pending)
        {
            if (!stop(voice) || load(voice + 1916) != 1)
                return false;
            ++requested;
        }
        current.entries[current.count++] = {key, age};
        return true;
    }
};
}
