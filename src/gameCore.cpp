#include "gameCore.h"

#include "threads/threadAffinity.h"
#include "threads/threadProfiler.h"

VkManager GameCore::vkManager;

int GameCore::startGame() {
    if (vkManager.init() == -1) return -1;

    salf::thread::affinityInit();
    logicThread.startThread();
    renderThread.startThread();
    salf::thread::affinityFinalize();
    eventThread.startThread();

    logicThread.stopThread();
    renderThread.stopThread();
    logicThread.joinThread();
    renderThread.joinThread();


    vkManager.cleanup();
    salf::thread::affinityShutdown();
    return 0;
}
