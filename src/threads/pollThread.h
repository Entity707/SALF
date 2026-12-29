#pragma once

#include "thread.h"
#include "input/eventHandler.h"
class GameCore;

namespace salf::thread {
    class PollThread : public Thread {
    public:
        PollThread(SPSC<input::Event>& eventsFromUI, SPSC<input::Event>& eventsToLogic,
                   SPSC<input::Event>& eventsToRender,
                   SPSC<input::Event>& eventsToUI) : Thread(CorePreference::PreferPCore), eventsFromUI(eventsFromUI),
                                                     eventsToLogic(eventsToLogic), eventsToRender(eventsToRender),
                                                     eventsToUI(eventsToUI) {}

        void startThread() override {
            applyAffinity();
            loop();
        }

    private:
        void loop() override;
        SPSC<input::Event>& eventsFromUI;
        SPSC<input::Event>& eventsToLogic;
        SPSC<input::Event>& eventsToRender;
        SPSC<input::Event>& eventsToUI;
    };
}
