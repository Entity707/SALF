#include "gameCore.h"


void GameCore::renderLoop() {

}

int GameCore::startGame() const {
    if (vkManager->init()==-1) return -1;

    return 0;
}

