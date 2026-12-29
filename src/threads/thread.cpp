#include <algorithm>
#include <chrono>
#include <cstdint>


#include "thread.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
#else
#include <ctime>
#endif

#if defined(_MSC_VER)
#include <intrin.h>
#if defined(_M_IX86) || defined(_M_X64)
#define CPU_PAUSE() _mm_pause()
#elif defined(_M_ARM) || defined(_M_ARM64)
#define CPU_PAUSE() __yield()
#else
#define CPU_PAUSE() std::atomic_signal_fence(std::memory_order_seq_cst)
#endif
#elif defined(__i386__) || defined(__x86_64__)
#include <immintrin.h>
#define CPU_PAUSE() _mm_pause()
#elif defined(__arm__) || defined(__aarch64__)
#define CPU_PAUSE() __asm__ __volatile__("yield" ::: "memory")
#else
#define CPU_PAUSE() std::atomic_signal_fence(std::memory_order_seq_cst)
#endif

namespace {
    bool supportsHighResTimer() noexcept {
#if defined(_WIN32)
        static const bool supported = []() noexcept {
            HANDLE h = CreateWaitableTimerExW(
                nullptr,
                nullptr,
                CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                TIMER_ALL_ACCESS
            );
            if (h) {
                CloseHandle(h);
                return true;
            }
            return false;
        }();
        return supported;
#else
        return true;
#endif
    }

    void highResShortSleep(int64_t nanoseconds) noexcept {
        if (nanoseconds <= 0) return;
#if defined(_WIN32)
        struct ThreadTimer {
            HANDLE handle = nullptr;

            ThreadTimer() noexcept {
                handle = CreateWaitableTimerExW(
                    nullptr,
                    nullptr,
                    CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                    TIMER_ALL_ACCESS
                );
            }

            ~ThreadTimer() noexcept {
                if (handle) CloseHandle(handle);
            }
        };

        thread_local ThreadTimer timer;
        if (timer.handle) {
            LARGE_INTEGER dueTime{};
            dueTime.QuadPart = -(nanoseconds / 100);
            if (dueTime.QuadPart == 0) dueTime.QuadPart = -1;

            if (SetWaitableTimerEx(timer.handle, &dueTime, 0, nullptr, nullptr, nullptr, 0)) {
                WaitForSingleObject(timer.handle, INFINITE);
            }
        }
#elif defined(__linux__)
        timespec req{};
        req.tv_sec = nanoseconds / 1000000000;
        req.tv_nsec = nanoseconds % 1000000000;
        clock_nanosleep(CLOCK_MONOTONIC, 0, &req, nullptr);
#else
        timespec req{};
        req.tv_sec = nanoseconds / 1000000000;
        req.tv_nsec = nanoseconds % 1000000000;
        nanosleep(&req, nullptr);
#endif
    }
}

namespace salf::thread::detail {
    int64_t getTime() noexcept {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch()
        ).count();
    }

    void spinWait(int64_t end) noexcept {
        constexpr int64_t maxHold = 10000000;
        constexpr int64_t minMargin = 1500000;
        constexpr int64_t maxMargin = 5000000;
        constexpr int64_t staleAfter = 1000000000;
        thread_local int64_t margin = minMargin;
        thread_local int64_t peakLate = 0;
        thread_local int64_t lastSleep = 0;

        int64_t start = getTime();
        if (start >= end) return;

        if (lastSleep != 0 && start - lastSleep > staleAfter) {
            peakLate /= 2;
            margin = std::clamp(peakLate * 2 + 100000, minMargin, maxMargin);
            lastSleep = start;
        }

        int64_t sleepTarget = end - margin;
        if (supportsHighResTimer() && start < sleepTarget) {
            int64_t sleepDuration = std::min(sleepTarget - start, maxHold);
            highResShortSleep(sleepDuration);
            lastSleep = start;

            const int64_t late = std::max<int64_t>(getTime() - (start + sleepDuration), 0);
            peakLate = std::max(late, peakLate - (peakLate >> 10));
            margin = std::clamp(peakLate * 2 + 100000, minMargin, maxMargin);
            return;
        }

        int64_t clampedEnd = std::min(end, start + maxHold);
        while (getTime() < clampedEnd) {
            CPU_PAUSE();
        }
    }
}
