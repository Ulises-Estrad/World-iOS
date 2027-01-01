#pragma once
#include <blockingconcurrentqueue.h>
#include <cstddef>
#include <cstring>

// One render queue per command type. Keep the producer for the lifetime
// of its thread so single commands and state batches share the same FIFO.
// A token must never be shared between threads or moved to another queue.
template<class Command>
class IOSRenderQueue
{
    moodycamel::BlockingConcurrentQueue<Command> queue;
    IOSRenderQueue() = default;

    auto& Producer()
    {
        static thread_local moodycamel::ProducerToken token(queue);
        return token;
    }

public:
    static IOSRenderQueue& Instance()
    {
        static IOSRenderQueue instance;
        return instance;
    }

    bool enqueue(const Command& command)
    {
        auto& token = Producer();
        return token.valid() ? queue.enqueue(token, command) : queue.enqueue(command);
    }

    bool enqueue_bulk(Command* first, std::size_t count)
    {
        if (!count) return true;
        auto& token = Producer();
        return token.valid() ? queue.enqueue_bulk(token, first, count) : queue.enqueue_bulk(first, count);
    }

    std::size_t wait_dequeue_bulk(Command* first, std::size_t count)
    {
        return queue.wait_dequeue_bulk(first, count);
    }
};

namespace IOSRender
{
// A clean binding is still resident. Compare exactly the range being
// updated, including signed zero and NaN payloads. Never bypass a reset,
// a push-constant invalidation or a pending partial update.
inline bool CanReuseConstants(bool dirty, const void* current, const void* incoming, std::size_t bytes)
{
    return !dirty && std::memcmp(current, incoming, bytes) == 0;
}
}
