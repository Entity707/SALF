#include "renderThread.h"

#include <cstdint>

#include "thread.h"
#include "threadAffinity.h"
#include "threadProfiler.h"
#include "SDL3/SDL_thread.h"
#include "gameCore.h"


void salf::thread::RenderThread::loop() {
    reservePCore();
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);

    ThreadProfiler& threadProfiler = ThreadProfiler::getInstance();

    // int64_t interval = 0;
    // threadProfiler.setTargetFps(0);//TODO: change this so its not hard coded

    // int64_t interval = 1388889;
    // threadProfiler.setTargetFps(720);

    // int64_t interval = 4166667;
    // threadProfiler.setTargetFps(240);

    int64_t interval = 8333333;
    threadProfiler.setTargetFps(120);

    // int64_t interval = 16666667;
    // threadProfiler.setTargetFps(60); //on macs 60 makes frame timing much more consistent

    // int64_t interval = 33333333;
    // threadProfiler.setTargetFps(30);

    int64_t targetTime = detail::getTime() + interval;

    while (running) {
        int64_t currentTime = detail::getTime();
        if (currentTime >= targetTime || interval == 0) {
            int64_t startTime = currentTime;
            FrameRateData frameData{};
            frameData.frameStart = startTime;
            GameCore::getVkManager().render(frameData);
            int64_t time = detail::getTime();
            if (interval != 0) {
                targetTime += interval;
                if (time > targetTime + interval) {
                    targetTime = time + interval;
                }
            }
            frameData.frameEnd = time;
            threadProfiler.submitFrameData(frameData);
        }
        if (interval != 0) {
            detail::spinWait(targetTime);
        }
    }
}
