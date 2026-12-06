#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <vector>

namespace nami::dsp
{
/** Single-producer (message thread) / single-consumer (audio thread) handoff of
    immutable, heap-allocated objects (wavetables, LFO shapes...).

    - publish() (message thread) never blocks the audio thread.
    - acquire() (audio thread) is wait-free: one atomic load, one atomic store,
      no allocation, no deallocation, no reference counting.
    - Objects are freed on the message thread by collectGarbage(), once the audio
      thread has acknowledged a newer generation.

    Safety argument: the audio thread only ever moves forward in generations and
    stores the generation it holds *after* switching. An item is freed only if
    its generation is strictly lower than the acknowledged one, so the item the
    audio thread is switching to (whose generation is >= the acknowledged one)
    can never be freed under its feet. */
template <typename T>
class RealtimeHandoff
{
public:
    RealtimeHandoff() = default;
    RealtimeHandoff(const RealtimeHandoff&) = delete;
    RealtimeHandoff& operator=(const RealtimeHandoff&) = delete;

    // ---- message thread ------------------------------------------------------
    void publish(std::shared_ptr<const T> object)
    {
        collectGarbage();
        auto item = std::make_unique<Item>();
        item->generation = ++lastGeneration;
        item->object = std::move(object);
        latest.store(item.get(), std::memory_order_release);
        items.push_back(std::move(item));
    }

    /** Last published object (message-thread view). */
    std::shared_ptr<const T> getPublished() const
    {
        return items.empty() ? nullptr : items.back()->object;
    }

    void collectGarbage()
    {
        const auto acknowledged = audioGeneration.load(std::memory_order_acquire);
        // Never free the newest item, nor anything the audio thread may still hold.
        for (size_t i = 0; i + 1 < items.size();)
        {
            if (items[i]->generation < acknowledged)
                items.erase(items.begin() + static_cast<std::ptrdiff_t>(i));
            else
                ++i;
        }
    }

    size_t numRetainedForTesting() const noexcept { return items.size(); }

    // ---- audio thread --------------------------------------------------------
    /** Picks up the latest published object; call once per block. */
    const T* acquire() noexcept
    {
        Item* l = latest.load(std::memory_order_acquire);
        if (l != current)
        {
            current = l;
            audioGeneration.store(l != nullptr ? l->generation : 0, std::memory_order_release);
        }
        return current != nullptr ? current->object.get() : nullptr;
    }

    const T* get() const noexcept { return current != nullptr ? current->object.get() : nullptr; }

private:
    struct Item
    {
        uint64_t generation = 0;
        std::shared_ptr<const T> object;
    };

    std::vector<std::unique_ptr<Item>> items; // message thread only
    uint64_t lastGeneration = 0;              // message thread only
    std::atomic<Item*> latest { nullptr };
    std::atomic<uint64_t> audioGeneration { 0 };
    Item* current = nullptr; // audio thread only
};
} // namespace nami::dsp
