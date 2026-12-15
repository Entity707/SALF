#pragma once
#include "thread.h"


class LogicThread : public Thread {
public:
    LogicThread() : Thread(salf::thread::CorePreference::PCore) {}

private:
    void loop() override;
};
