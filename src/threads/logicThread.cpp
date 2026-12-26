#include "logicThread.h"

#include "SDL3/SDL_thread.h"
#include "thread.h"
#include "threadAffinity.h"
#include "threadProfiler.h"
#include "input/eventHandler.h"
#include <cstdint>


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
            if (time > targetTime + interval*20) {
                targetTime = time - interval*20;
            }
            threadProfiler.submitTickData(TickRateData{
                startTime, time
            });
        }

        detail::spinWait(targetTime);
    }
}
