#include "pollThread.h"

#include "threadProfiler.h"
#include "input/eventHandler.h"

void PollThread::loop() {
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_HIGH);
    int64_t interval = 2000000;
    int64_t targetTime = salf::thread::detail::getTime() + interval;
    auto& eventHandler = EventHandler::getInstance();
    auto& threadProfiler = ThreadProfiler::getInstance();
    while (running) {
        int64_t currentTime = salf::thread::detail::getTime();
        if (currentTime >= targetTime) {
            eventHandler.poll();
            targetTime += interval;
            int64_t time = salf::thread::detail::getTime();
            if (time > targetTime+interval) {
                targetTime = time + interval;
            }
            threadProfiler.submitPollData(salf::thread::PollRateData{currentTime, time});
        }
        salf::thread::detail::spinWait(targetTime);
    }
}
