#pragma once
#include "thread.h"
#include "input/eventHandler.h"
#include "screens/screen.h"
#include "ui/uiElement.h"
#include "vk/vkManager.h"

namespace salf::thread {
    class RenderThread : public Thread {
    public:
        RenderThread(TripleBuffer<screen::ScreenData>& screenDataFromLogic,
                     TripleBuffer<std::vector<vk::Element2D>>& uiElementsFromUI, SPSC<input::Event>& eventsFromPoll,
                     SPSC<input::Event>& eventsToLogic) : Thread(CorePreference::PCore),
                                                          screenDataFromLogic(screenDataFromLogic),
                                                          uiElementsFromUI(uiElementsFromUI),
                                                          eventsFromPoll(eventsFromPoll),
                                                          eventsToLogic(eventsToLogic) {}

    private:
        void loop() override;
        TripleBuffer<screen::ScreenData>& screenDataFromLogic;
        TripleBuffer<std::vector<vk::Element2D>>& uiElementsFromUI;
        SPSC<input::Event>& eventsFromPoll;
        SPSC<input::Event>& eventsToLogic;
    };
}
