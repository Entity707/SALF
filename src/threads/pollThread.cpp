#include "pollThread.h"

#include "thread.h"
#include "threadProfiler.h"
#include "input/eventHandler.h"
#include <cstdint>

void salf::thread::PollThread::loop() {
    int64_t interval = 2000000;
    int64_t targetTime = detail::getTime() + interval;
    auto& eventHandler = input::EventHandler::getInstance();
    auto& threadProfiler = ThreadProfiler::getInstance();
    while (running) {
        int64_t currentTime = detail::getTime();
        if (currentTime >= targetTime) {
            eventHandler.poll();
            targetTime += interval;
            int64_t time = detail::getTime();
            if (time > targetTime + interval) {
                targetTime = time + interval;
            }
            threadProfiler.submitPollData(PollRateData{currentTime, time});
        }
        detail::spinWait(targetTime);
    }
}
