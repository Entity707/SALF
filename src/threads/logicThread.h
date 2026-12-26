#pragma once
#include "thread.h"
class GameCore;

namespace salf::thread {
    class LogicThread : public Thread {
    public:
        LogicThread() : Thread(CorePreference::PCore) {}

    private:
        void loop() override;
        
    };
}
