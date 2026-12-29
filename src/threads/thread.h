#pragma once
#include <cstdint>
#include <thread>
#include "SDL3/SDL_thread.h"
#ifdef __APPLE__
#include <pthread/qos.h>
#endif
#include "threadAffinity.h"

namespace salf::thread::detail {
    int64_t getTime() noexcept;

    void spinWait(int64_t end) noexcept;
}

namespace salf::thread {
    enum class CorePreference {
        None,
        PCore,
        PreferPCore,
        ECore
    };

    class Thread {
    public:
        explicit Thread(
            CorePreference preference = CorePreference::None) noexcept : corePreference(preference) {}

        virtual ~Thread() {
            stopThread();
        }


        void reserveCores() noexcept {
            if (corePreference == CorePreference::PCore) reservePCore();
            else if (corePreference == CorePreference::PreferPCore) pCoreTicket = reserveOptionalPCore();
            else if (corePreference == CorePreference::ECore) reserveECore();
        }

        virtual void startThread() {
            reserveCores();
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

    protected:
        void applyAffinity() noexcept {
#ifdef __APPLE__
            if (corePreference == CorePreference::PCore || corePreference == CorePreference::PreferPCore)
                pthread_set_qos_class_self_np(QOS_CLASS_USER_INTERACTIVE, 0);
            else
                pthread_set_qos_class_self_np(QOS_CLASS_DEFAULT, 0);
#else
            SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);

            if (corePreference == CorePreference::PCore) waitAndApplyPCores();
            else if (corePreference == CorePreference::PreferPCore) waitAndApplyOptionalPCores(pCoreTicket);
            else if (corePreference == CorePreference::ECore) waitAndApplyECores();
#endif
        }

        std::atomic_bool running = true;

    private:
        virtual void loop() = 0;
        std::jthread thread;
        CorePreference corePreference;
        int pCoreTicket = 0;

        void threadEntry() {
            applyAffinity();
            loop();
        }
    };
}
