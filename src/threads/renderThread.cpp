#include "renderThread.h"

#include <iostream>

#include "gameCore.h"
#include "threadAffinity.h"
#include "threadProfiler.h"
#include "SDL3/SDL_thread.h"


void RenderThread::loop() {
    salf::thread::reservePCore();
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
    int64_t interval = 1388889;
    ThreadProfiler::getInstance().setTargetFps(720);//TODO: change this so its not hard coded
    int64_t targetTime = salf::thread::detail::getTime() + interval;
    ThreadProfiler &threadProfiler = ThreadProfiler::getInstance();
    while (running) {
        int64_t currentTime = salf::thread::detail::getTime();
        if (currentTime >= targetTime || interval == 0) {
            int64_t startTime = currentTime;
            if (interval != 0) {
                targetTime += interval;
                if (currentTime > targetTime) {
                    targetTime = currentTime + interval;
                }
            }


            GameCore::getVkManager().render();

            threadProfiler.submitFrameData(salf::thread::FrameData{startTime, salf::thread::detail::getTime()});
        }
        if (interval != 0) {
            salf::thread::detail::spinWait(targetTime);
        }
    }
}
