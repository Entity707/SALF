#pragma once
#include <cstdint>
#include <thread>

namespace salf::thread::detail {
    int64_t getTime() noexcept;

    void spinWait(int64_t end) noexcept;
}

class Thread {
public:
    virtual ~Thread() = default;

    virtual void startThread() {
        thread = std::jthread(&Thread::loop, this);
    }

    void stopThread() {
        running = false;
    };
private:
    virtual void loop() = 0;
    std::jthread thread;
protected:
    std::atomic_bool running = true;
};