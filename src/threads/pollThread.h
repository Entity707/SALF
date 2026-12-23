#pragma once

#include "thread.h"
class GameCore;

namespace salf::thread {
    class PollThread : public Thread {
    public:
        void startThread() override {
            loop();
        }

    private:
        void loop() override;
    };
}
