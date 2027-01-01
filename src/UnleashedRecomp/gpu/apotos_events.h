#pragma once

#include <cstdint>
#include <string_view>

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#endif

namespace ApotosEvents
{
// Match the loaded stage archive. Menus, bosses and other countries keep
// their existing event loop, as do pauses, movies and loading screens.
constexpr bool Course(std::string_view stage, std::string_view movie)
{
    if (movie != "none") return false;
    return stage == "ActD_MykonosAct1" || stage == "ActD_MykonosAct2" ||
           stage == "ActD_MykonosAct5" || stage == "ActD_SubMykonos_01" ||
           stage == "ActD_SubMykonos_02" || stage == "ActD_SubMykonos_04" ||
           stage == "ActD_SubMykonos_05";
}

constexpr bool Active(bool course, bool loading, bool paused, bool suspended, bool adaptive)
{
    return course && adaptive && !loading && !paused && !suspended;
}

#if defined(__APPLE__)
// Match SDL UIKit's default run-loop mode and return after the first source.
// Poll-only devices still need regular SDL_JoystickUpdate calls. Request
// at most 3 ms between idle pumps. Return false if there is no running loop.
inline bool Wait()
{
    const auto result = CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.003, true);
    return result == kCFRunLoopRunHandledSource || result == kCFRunLoopRunTimedOut;
}
#endif
}
