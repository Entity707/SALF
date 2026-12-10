#include "gameCore.h"

VkManager GameCore::vkManager;

int GameCore::startGame() {
    if (vkManager.init()==-1) return -1;
    logicThread.startThread();
    renderThread.startThread();
    eventThread.startThread();
    return 0;
}

