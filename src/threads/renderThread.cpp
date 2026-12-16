#include "renderThread.h"

#include <iostream>

#include "gameCore.h"
#include "threadAffinity.h"
#include "threadProfiler.h"
#include "SDL3/SDL_thread.h"


void RenderThread::loop() {
    salf::thread::reservePCore();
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

    int64_t targetTime = salf::thread::detail::getTime() + interval;

    while (running) {
        int64_t currentTime = salf::thread::detail::getTime();
        if (currentTime >= targetTime || interval == 0) {

            int64_t startTime = currentTime;
            salf::thread::FrameData frameData{};
            frameData.frameStart = startTime;
            GameCore::getVkManager().render(frameData);
            if (interval != 0) {
                targetTime += interval;
                int64_t time = salf::thread::detail::getTime();
                if (time > targetTime+interval) {
                    targetTime = time + interval;
                }
            }
            frameData.frameEnd = salf::thread::detail::getTime();
            threadProfiler.submitFrameData(frameData);
        }
        if (interval != 0) {
            salf::thread::detail::spinWait(targetTime);
        }
    }
}
