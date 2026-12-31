#include "pollThread.h"

#include "thread.h"
#include "threadProfiler.h"
#include "input/eventHandler.h"
#include <cstdint>

void salf::thread::PollThread::loop() {
    auto& eventHandler = input::EventHandler::getInstance();
    auto& threadProfiler = ThreadProfiler::getInstance();
    while (running) {
        eventHandler.waitAndPoll(threadProfiler);
    }
}
