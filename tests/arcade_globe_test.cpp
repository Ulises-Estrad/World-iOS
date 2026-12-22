#ifdef NDEBUG
#undef NDEBUG
#endif
#include "arcade_globe.h"
#include <cassert>
#include <limits>

using namespace ArcadeGlobe;

int main()
{
    // Landmarks from the game's map. Exercise both directions across the
    // longitude seam and the near-polar Holoska view.
    const Angles countries[] = {
        direction(.123875f, .557741f, 5.00102f), direction(2.64473f, 2.83294f, 3.26598f),
        direction(3.15941f, -.102719f, -3.91436f), direction(2.58806f, -1.63837f, 4.04099f),
        direction(-.2f, 4.7f, -1.7f), direction(-4.98987f, .331969f, -.93907f),
        direction(.100063f, -2.40289f, -4.37866f), direction(-4.24069f, -2.10438f, 1.84234f),
        direction(-3.44165f, 3.5243f, 1.23982f)
    };
    const auto nan = std::numeric_limits<float>::quiet_NaN();
    assert(!direction(0, 0, 0).valid() && !direction(nan, 1, 1).valid());
    assert(!project({0, 0}, {0, 180}, 1, 23).alpha);
    assert(!project({0, 0}, {}, 1, 23).alpha);
    assert(!project({0, 0}, {0, 0}, 9, 23).alpha);
    assert(project({0, 0}, {0, 10}, 1, 23).x > 640);
    assert(project({0, 0}, {-10, 0}, 1, 23).y < 360);
    for (int fps : {30, 60, 120})
    {
        Orbit path;
        Angles view{0, 179};
        assert(path.advance(view, {0, -179}, nan).yaw == view.yaw);
        assert(path.advance(view, {}, 1.f).yaw == view.yaw);
        assert(path.advance(view, {0, -179}, 0).yaw == view.yaw);
        assert(path.advance(view, {0, -179}, 2.f).yaw > view.yaw);
        int selected = 0;
        auto tick = [&](int id) {
            const auto next = path.advance(view, countries[id], 1.f / fps);
            assert(next.valid());
            assert(std::hypot(next.yaw - view.yaw, next.pitch - view.pitch) < 72.f / fps + .001f);
            const auto pin = project(next, countries[id], id, 23.f);
            // Project the solar disc back through the game's view basis.
            // Its bright center belongs above the planet and below the title.
            const auto light = sunPosition(next, 80.f);
            const float a = next.pitch * Radians, b = next.yaw * Radians;
            const float axis = light[0] * std::sin(b) + light[2] * std::cos(b);
            const float side = light[0] * std::cos(b) - light[2] * std::sin(b);
            const float up = axis * std::sin(a) + light[1] * std::cos(a);
            const float depth = 23.f - axis * std::cos(a) + light[1] * std::sin(a);
            assert(depth > 23.f && std::abs(side / depth) < .063f);
            assert(std::abs(up / depth - .197f) < .0001f);
            if (pin.alpha)
            {
                assert(pin.country == id);
                assert(pin.x - 25 > 438 && pin.x + 25 < 850);
                assert(pin.y - 42 > 107 && pin.y < 609);
            }
            view = next;
        };
        for (int i = 0; i < 500; ++i)
        {
            selected = (selected + ((i % 37 < 20 || i % 2) ? 1 : 8)) % 9;
            for (int j = 0; j < fps / 10; ++j) tick(selected);
        }
        for (int id : {0, 3, 1, 2, 6, 4, 5, 7, 8, 0})
        {
            for (int i = 0; i < fps * 5; ++i) tick(id);
            const auto pin = project(view, countries[id], id, 23.f);
            assert(pin.country == id && pin.alpha == 255);
            assert(pin.x == 640 && pin.y == 360);
        }
    }
}
