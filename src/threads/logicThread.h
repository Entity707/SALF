#pragma once
#include "thread.h"
#include "input/eventHandler.h"
#include "screens/screen.h"
class GameCore;

namespace salf::thread {
    class LogicThread : public Thread {
    public:
        LogicThread(SPSC<input::Event>& eventsFromRender, SPSC<input::Event>& eventsFromUI,
                    SPSC<input::Event>& eventsFromPoll, TripleBuffer<screen::ScreenData>& screenDataToRender,
                    TripleBuffer<screen::ScreenData>& screenDataToUI) : Thread(CorePreference::PCore),
                                                                        eventsFromRender(eventsFromRender),
                                                                        eventsFromUI(eventsFromUI),
                                                                        eventsFromPoll(eventsFromPoll),
                                                                        screenDataToRender(screenDataToRender),
                                                                        screenDataToUI(screenDataToUI) {}

    private:
        void loop() override;
        SPSC<input::Event>& eventsFromRender;
        SPSC<input::Event>& eventsFromUI;
        SPSC<input::Event>& eventsFromPoll;

        TripleBuffer<screen::ScreenData>& screenDataToRender;
        TripleBuffer<screen::ScreenData>& screenDataToUI;
    };
}