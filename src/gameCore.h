#pragma once
#include "threads/eventThread.h"
#include "vk/vkManager.h"

class GameCore {
public:
    int startGame();
    GameCore() {
        vkManager = new VkManager();
    };
private:
    EventThread eventThread;
    VkManager* vkManager;
    bool running = true;

};
