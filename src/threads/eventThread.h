#pragma once
#include <thread>


class EventThread {
public:
    void startThread() noexcept;
private:
    std::jthread thread;

};
