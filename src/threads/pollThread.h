#pragma once
#include <thread>

#include "thread.h"

class PollThread : public Thread {
public:
    void startThread() override {
        loop();
    }

private:
    void loop() override;
};
