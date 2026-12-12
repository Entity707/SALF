#include "renderThread.h"

#include <iostream>

#include "gameCore.h"
#include "threadProfiler.h"


void RenderThread::loop() {
    int64_t interval = 1388889;
    int64_t targetTime = salf::thread::detail::getTime() + interval;
    ThreadProfiler &threadProfiler = ThreadProfiler::getInstance();
    while (running) {
        int64_t currentTime = salf::thread::detail::getTime();
        if (currentTime >= targetTime || interval == 0) {
            int64_t startTime = currentTime;
            if (interval != 0) {
                targetTime += interval;
                if (currentTime > targetTime + interval * 2) {
                    targetTime = currentTime + interval;
                }
            }


            GameCore::getVkManager().render();

            threadProfiler.submitFrameData(salf::thread::FrameData{startTime, salf::thread::detail::getTime()});
        }

        salf::thread::detail::spinWait(targetTime);
    }
}
