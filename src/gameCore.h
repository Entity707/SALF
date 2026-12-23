#pragma once
#include "threads/pollThread.h"
#include "threads/logicThread.h"
#include "threads/renderThread.h"
#include "threads/uiThread.h"
#include "vk/vkManager.h"

namespace salf {
    class GameCore {
    public:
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
        thread::PollThread pollThread;
        thread::RenderThread renderThread;
        thread::LogicThread logicThread;
        thread::UIThread uiThread;
        static vk::VkManager vkManager;
        bool running = true;
    };
}
