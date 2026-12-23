#include "logicThread.h"

#include "threadAffinity.h"
#include "threadProfiler.h"
#include "input/eventHandler.h"


void salf::thread::LogicThread::loop() {
    reservePCore();
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
    int64_t interval = 75000000;
    int64_t targetTime = detail::getTime() + interval;
    auto& eventHandler = input::EventHandler::getInstance();
    ThreadProfiler& threadProfiler = ThreadProfiler::getInstance();
    while (running) {
        int64_t currentTime = detail::getTime();
        if (currentTime >= targetTime) {
            int64_t startTime = currentTime;

            eventHandler.tick();
            //TODO: logic
            targetTime += interval;
            int64_t time = detail::getTime();
            if (time > targetTime + interval) {
                targetTime = time + interval;
            }
            ThreadProfiler::getInstance().submitTickData(TickRateData{
                startTime, time
            });
        }

        detail::spinWait(targetTime);
    }
}
