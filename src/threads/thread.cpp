#include <algorithm>
#include <chrono>
#include <atomic>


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
#include <time.h>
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
    std::atomic_bool hasWindowsAndLowRes = false;

    void highResShortSleep(int64_t nanoseconds) noexcept {
#if defined(_WIN32)
        struct ThreadTimer {
            HANDLE handle = nullptr;

            ThreadTimer() noexcept {
                // available on Windows 10 1803+ and Windows 11
                handle = CreateWaitableTimerExW(
                    nullptr,
                    nullptr,
                    CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                    TIMER_ALL_ACCESS
                );
            }

            ~ThreadTimer() noexcept {
                if (handle) {
                    CloseHandle(handle);
                }
            }
        };

        thread_local ThreadTimer timer;
        if (timer.handle) {
            LARGE_INTEGER dueTime{};
            dueTime.QuadPart = -((nanoseconds > 0 ? nanoseconds : 100) / 100);
            if (dueTime.QuadPart == 0) {
                dueTime.QuadPart = -1;
            }

            if (SetWaitableTimerEx(timer.handle, &dueTime, 0, nullptr, nullptr, nullptr, 0)) {
                WaitForSingleObject(timer.handle, INFINITE);
                return;
            }
        }
        hasWindowsAndLowRes = true;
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
        constexpr int64_t maxWait = 2000000; //2ms
        int64_t start = getTime();
        if (start >= end) return;

        int64_t clampedEnd = std::min(end, start + maxWait);
        int64_t difference = clampedEnd - start;

        if (!hasWindowsAndLowRes && difference > 500000) {
            highResShortSleep(difference - 500000);
        }

        while (getTime() < clampedEnd) {
            CPU_PAUSE();
        }
    }
}
