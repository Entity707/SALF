#pragma once
#include "vk/vkManager.h"

class GameCore {
public:
    int startGame();
private:
    VkManager* vkManager;
};
