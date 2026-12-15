#pragma once
#include "thread.h"


class RenderThread : public Thread {
public:
    RenderThread() : Thread(salf::thread::CorePreference::PCore) {}

private:
    void loop() override;
};
