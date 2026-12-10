#pragma once
#include "thread.h"


class RenderThread : public Thread {
private:
    void loop() override;
};
