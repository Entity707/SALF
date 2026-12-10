#include "renderThread.h"

#include "gameCore.h"


void RenderThread::loop() {
    int64_t interval = 10000000;
    int64_t targetTime = salf::thread::detail::getTime() + interval;
    while (running) {
        int64_t currentTime = salf::thread::detail::getTime();
        if (currentTime >= targetTime) {
            GameCore::getVkManager().render();
            targetTime += interval;
            if (currentTime > targetTime + interval * 2) {
                targetTime = currentTime + interval;
            }
        }

        salf::thread::detail::spinWait(targetTime);
    }
}
