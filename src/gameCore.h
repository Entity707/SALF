#pragma once
#include "vk/vkManager.h"

class GameCore {
public:
    int startGame() const;
    GameCore() {
        vkManager = new VkManager();
    };
private:
    VkManager* vkManager;
    bool running = true;

    void renderLoop();
};
