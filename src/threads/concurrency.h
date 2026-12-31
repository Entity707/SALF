#pragma once
#include <atomic>
#include <cstdint>

#include "moodyCamel/readerwriterqueue.h"

namespace salf::thread {
    template <typename T>
    using SPSC = moodycamel::ReaderWriterQueue<T>;

    template <typename T>
    class TripleBuffer {
    public:
        explicit TripleBuffer(const T& initial = T{}) : bitmask(0x01), back(0), front(2) {
            instances[0].value = initial;
            instances[1].value = initial;
            instances[2].value = initial;
        }

        T& writeBuffer() {
            return instances[back].value;
        }

        void publish() {
            uint8_t newMid = back | 0x04;
            uint8_t oldMid = bitmask.exchange(newMid, std::memory_order_acq_rel);
            back = oldMid & 0x03;
        }

        const T& read() {
            if (bitmask.load(std::memory_order_relaxed) & 0x04) {
                uint8_t oldMid = bitmask.exchange(front, std::memory_order_acq_rel);
                front = oldMid & 0x03;
            }
            return instances[front].value;
        }

    private:
        alignas(64) std::atomic_uint8_t bitmask;
        alignas(64) uint8_t back;
        alignas(64) uint8_t front;

        struct alignas(64) Slot {
            T value;
        };

        Slot instances[3];
    };
}
