#include "apotos_audio.h"
#include <array>
#include <cassert>
#include <cstdio>

int main()
{
    using ApotosAudio::Retirement;
    Retirement pass;
    constexpr uint32_t node = 4, owner = 128, table = 256, voice = 512;
    std::array<uint32_t, 4096> ram{};
    auto load = [&](uint32_t offset) { return ram.at(offset); };
    ram[node] = owner;
    ram[owner] = table;
    ram[table + 4] = 0x82E5AB10u;
    ram[owner + 12] = voice;
    ram[voice] = 0x82194C78u;
    ram[voice + 1896] = 2;
    ram[voice + 1928] = 1;
    unsigned stops = 0;
    auto stop = [&](uint32_t player) {
        assert(player == voice);
        ++stops;
        ram[player + 1916] = 1;
        return true;
    };
    auto attempt = [&]() { return pass.Defer(node, 8, load, stop); };
    pass.Begin(false, 8);
    assert(!attempt());
    pass.Begin(true, 7);
    assert(!attempt());
    pass.Begin(true, 8);
    assert(!pass.Defer(0, 8, load, stop));
    for (const auto slot : {node, table + 4, owner + 12, voice, voice + 1928})
    {
        const auto value = ram[slot];
        ram[slot] = 0;
        assert(!attempt());
        ram[slot] = value;
    }
    for (const auto state : {0u, 3u, 4u, 7u})
    {
        ram[voice + 1896] = state;
        assert(!attempt());
    }
    ram[voice + 1896] = 1;
    ram[voice + 1932] = 1;
    assert(!attempt());
    ram[voice + 1932] = 0;
    ram[voice + 1916] = 2;
    assert(!attempt());
    ram[voice + 1916] = 0;
    assert(!pass.Defer(node, 8, load, [](uint32_t) { return false; }));
    assert(!pass.Defer(node, 8, load, [](uint32_t) { return true; }));
    assert(!stops && !pass.requested);

    // All three releases in one Act 4 update must request their stop before
    // any destructor is forced to wait. Exercise the full capacity as well.
    for (unsigned i = 0; i <= Retirement::Capacity; ++i)
    {
        const auto obj = owner + 1000 + i * 16;
        ram[node] = obj;
        ram[obj] = table;
        ram[obj + 12] = voice;
        ram[voice + 1916] = 0;
        assert(attempt() == (i < Retirement::Capacity));
    }
    assert(stops == Retirement::Capacity && pass.requested == stops);
    ram[node] = owner + 1000;
    ram[voice + 1916] = 1;
    pass.Begin(true, 8);
    assert(attempt() && pass.requested == 0);
    pass.Begin(true, 8);
    assert(!attempt()); // no indefinite retry even when the backend stalls
    assert(stops == Retirement::Capacity);

    pass.Begin(false, 8);
    assert(!attempt());
    pass.Begin(true, 8);
    ram[voice + 1896] = 2;
    ram[voice + 1928] = 2;
    assert(attempt() && pass.requested == 1); // upgrade a pending soft stop
    pass.Begin(true, 8);
    ram[voice + 1928] = 0;
    assert(!attempt()); // completion reaches the original release immediately
    ram[voice + 1924] = 1;
    assert(attempt());
    pass.Begin(true, 10);
    assert(pass.Defer(node, 10, load, stop)); // epoch breaks the prior streak
    pass.Begin(true, 10);
    assert(pass.Defer(node, 10, load, stop));
    assert(stops == Retirement::Capacity + 2);
    std::puts("Apotos voice retirement checks passed");
}
