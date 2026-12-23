#pragma once
#include "thread.h"

namespace salf::thread {
    class RenderThread : public Thread {
    public:
        RenderThread() : Thread(CorePreference::PCore) {}

    private:
        void loop() override;
    };
}
