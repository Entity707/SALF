#pragma once
#include <thread>

#include "thread.h"

class EventThread : public Thread {
public:
    void startThread() override {
        loop();
    }

private:
    void loop() override;
};
