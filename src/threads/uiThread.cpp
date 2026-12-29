#include "uiThread.h"

#include "thread.h"
#include "threadProfiler.h"
#include <cstdint>

void salf::thread::UIThread::loop() {
    int64_t interval = 8333333;
    int64_t targetTime = detail::getTime() + interval;
    auto& threadProfiler = ThreadProfiler::getInstance();
    while (running) {
        int64_t currentTime = detail::getTime();
        if (currentTime >= targetTime) {
            int64_t startTime = currentTime;
            UIRateData uiData{};
            uiData.uiStart = startTime;
            //TODO: DO UI STUFF
            int64_t time = detail::getTime();
            targetTime += interval;
            if (time > targetTime + interval) {
                targetTime = time + interval;
            }
            uiData.uiEnd = time;
            threadProfiler.submitUIData(uiData);
        }
        detail::spinWait(targetTime);
    }
}
