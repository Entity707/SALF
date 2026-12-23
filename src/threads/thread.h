#pragma once
#include <cstdint>
#include <thread>

#include "threadAffinity.h"

namespace salf::thread::detail {
    int64_t getTime() noexcept;

    void spinWait(int64_t end) noexcept;
}

namespace salf::thread {
    enum class CorePreference {
        None,
        PCore,
        ECore
    };

    class Thread {
    public:
        explicit Thread(
            CorePreference preference = CorePreference::None) noexcept : corePreference(
            preference) {}

        virtual ~Thread() {
            stopThread();
        }

        virtual void startThread() {
            if (corePreference == CorePreference::PCore) {
                reservePCore();
            }
            else if (corePreference == CorePreference::ECore) {
                reserveECore();
            }
            running.store(true, std::memory_order_relaxed);
            thread = std::jthread(&Thread::threadEntry, this);
        }

        void stopThread() noexcept {
            running.store(false, std::memory_order_relaxed);
        };

        void joinThread() {
            if (thread.joinable()) {
                thread.join();
            }
        }

    private:
        virtual void loop() = 0;
        std::jthread thread;
        CorePreference corePreference;

        void threadEntry() {
            if (corePreference == CorePreference::PCore) {
                waitAndApplyPCores();
            }
            else if (corePreference == CorePreference::ECore) {
                waitAndApplyECores();
            }
            loop();
        }

    protected:
        std::atomic_bool running = true;
    };
}
