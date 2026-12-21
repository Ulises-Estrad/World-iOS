#pragma once
#include <atomic>

namespace ArcadeOptions
{
// Set only on confirmation. The embedded game consumes this request
// between updates and owns the asynchronous voice-archive job.
inline std::atomic<bool> applyingVoice{false};
}
