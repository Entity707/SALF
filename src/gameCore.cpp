#include "gameCore.h"

int GameCore::startGame() {
    vkManager = new VkManager();
    if (vkManager->init()==-1) return -1;
    return 0;
}
