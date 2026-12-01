#include "gameCore.h"


void renderLoop() {

}

int GameCore::startGame() {
    if (vkManager->init()==-1) return -1;

    return 0;
}

