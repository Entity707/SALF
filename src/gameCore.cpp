#include "gameCore.h"

#include "threads/threadAffinity.h"
#include "threads/threadProfiler.h"

salf::vk::VkManager salf::GameCore::vkManager;

int salf::GameCore::startGame() {
    if (vkManager.init() == -1) return -1;
    thread::affinityInit();
    logicThread.startThread();
    renderThread.startThread();
    uiThread.startThread();
    thread::affinityFinalize();
    pollThread.startThread();
    logicThread.stopThread();
    renderThread.stopThread();
    logicThread.joinThread();
    renderThread.joinThread();
    uiThread.joinThread();
    vkManager.cleanup();
    thread::affinityShutdown();
    return 0;
}
