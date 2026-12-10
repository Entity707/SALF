#pragma once
#include "thread.h"


class LogicThread : public Thread{
private:
    void loop() override;
};
