#include "logicThread.h"

#include "threadAffinity.h"
#include "threadProfiler.h"
#include "input/eventHandler.h"


void LogicThread::loop() {
    salf::thread::reservePCore();
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
    int64_t interval = 75000000;
    int64_t targetTime = salf::thread::detail::getTime() + interval;
    auto& eventHandler = EventHandler::getInstance();
    ThreadProfiler& threadProfiler = ThreadProfiler::getInstance();
    while (running) {
        int64_t currentTime = salf::thread::detail::getTime();
        if (currentTime >= targetTime) {
            int64_t startTime = currentTime;
            targetTime += interval;
            if (currentTime > targetTime) {
                targetTime = currentTime + interval;
            }

            eventHandler.tick();
            //TODO: logic

            ThreadProfiler::getInstance().submitTickData(salf::thread::TickData{
                startTime, salf::thread::detail::getTime()
            });
        }

        salf::thread::detail::spinWait(targetTime);
    }
}
