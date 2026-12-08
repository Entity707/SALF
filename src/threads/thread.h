#pragma once
#include <cstdint>

namespace salf::thread::detail {
    int64_t getTime() noexcept;

    void spinWait(int64_t end) noexcept;
}

class Thread {
public:
    virtual void startThread();
    void stopThread() {
        running = false;
    };
private:
    std::atomic_bool running = true;
};