#include "gameCore.h"



int GameCore::startGame() {
    if (vkManager->init()==-1) return -1;
    eventThread.startThread();
    return 0;
}

