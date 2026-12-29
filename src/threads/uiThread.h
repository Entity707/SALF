#pragma once
#include "concurrency.h"
#include "thread.h"
#include "input/eventHandler.h"
#include "screens/screen.h"
#include <vector>
#include "vk/vkManager.h"


class GameCore;

namespace salf::thread {
    class UIThread : public Thread {
    public:
        UIThread(TripleBuffer<screen::ScreenData>& screenDataFromLogic, SPSC<input::Event>& eventFromPoll,
                 SPSC<input::Event>& eventToLogic, TripleBuffer<std::vector<vk::Element2D>>& uiElementsToRender,
                 SPSC<input::Event>& eventToPoll) : Thread(CorePreference::PreferPCore), screenDataFromLogic(screenDataFromLogic),
                                                    eventFromPoll(eventFromPoll), eventToLogic(eventToLogic),
                                                    uiElementsToRender(uiElementsToRender),
                                                    eventToPoll(eventToPoll) {}

    private:
        void loop() override;
        TripleBuffer<screen::ScreenData>& screenDataFromLogic;
        SPSC<input::Event>& eventFromPoll;
        SPSC<input::Event>& eventToLogic;
        TripleBuffer<std::vector<vk::Element2D>>& uiElementsToRender;
        SPSC<input::Event>& eventToPoll;
    };
}
