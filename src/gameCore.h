#pragma once
#include "threads/pollThread.h"
#include "threads/logicThread.h"
#include "threads/renderThread.h"
#include "vk/vkManager.h"

class GameCore {
public:
    int startGame();

    static VkManager& getVkManager() {
        return vkManager;
    }

private:
    PollThread eventThread;
    RenderThread renderThread;
    LogicThread logicThread;
    static VkManager vkManager;
    bool running = true;
};
