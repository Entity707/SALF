#include "eventThread.h"

#include "input/eventHandler.h"

void EventThread::loop() {
    int64_t interval = 10000000;
    int64_t targetTime = salf::thread::detail::getTime() + interval;
    auto& eventHandler = EventHandler::getInstance();
    while (running) {
        int64_t currentTime = salf::thread::detail::getTime();
        if (currentTime >= targetTime) {
            eventHandler.poll();
            targetTime += interval;
            if (currentTime > targetTime + interval*2) {
                targetTime = currentTime + interval;
            }
        }

        salf::thread::detail::spinWait(targetTime);
    }
}

