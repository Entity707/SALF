#pragma once
#include <thread>

#include "thread.h"

class EventThread : Thread{
public:
    void startThread()override {
        loop();
    }
private:
    void loop() override;
};
