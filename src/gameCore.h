#pragma once
#include "screens/screen.h"
#include "threads/pollThread.h"
#include "threads/logicThread.h"
#include "threads/renderThread.h"
#include "threads/uiThread.h"
#include "vk/vkManager.h"

namespace salf {
    class GameCore {
    public:
        GameCore() : logicThread(renderToLogicEvents, uiToLogicEvents, pollToLogicEvents, logicToRenderScreenData,
                                 logicToUIScreenData),
                     renderThread(logicToRenderScreenData, uiToRenderUIElements, pollToRenderEvents,
                                  renderToLogicEvents),
                     uiThread(logicToUIScreenData, pollToUIEvents, uiToLogicEvents, uiToRenderUIElements,
                              uiToPollEvents),
                     pollThread(uiToPollEvents, pollToLogicEvents, pollToRenderEvents, pollToUIEvents) {}

        int startGame();

        static vk::VkManager& getVkManager() {
            return vkManager;
        }

        thread::Thread* getPollThread() {
            return &pollThread;
        }

        thread::Thread* getRenderThread() {
            return &renderThread;
        }

        thread::Thread* getLogicThread() {
            return &logicThread;
        }

        thread::Thread* getUIThread() {
            return &uiThread;
        }

    private:
        thread::SPSC<input::Event> renderToLogicEvents;
        thread::SPSC<input::Event> uiToLogicEvents;
        thread::SPSC<input::Event> pollToLogicEvents;
        thread::SPSC<input::Event> pollToRenderEvents;
        thread::SPSC<input::Event> pollToUIEvents;
        thread::SPSC<input::Event> uiToPollEvents;

        thread::TripleBuffer<std::vector<vk::Element2D>> uiToRenderUIElements;
        thread::TripleBuffer<screen::ScreenData> logicToRenderScreenData;
        thread::TripleBuffer<screen::ScreenData> logicToUIScreenData;

        thread::LogicThread logicThread;
        thread::RenderThread renderThread;
        thread::UIThread uiThread;
        thread::PollThread pollThread;
        static vk::VkManager vkManager;
        bool running = true;
    };
}