#pragma once
#include "thread.h"
class GameCore;

namespace salf::thread {
    class UIThread : public Thread {
    private:
        void loop() override;
    };
}
