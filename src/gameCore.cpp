#include "gameCore.h"

#include "threads/threadAffinity.h"
#include "vk/vkManager.h"

salf::vk::VkManager salf::GameCore::vkManager;

int salf::GameCore::startGame() {
    if (vkManager.init() == -1) return -1;
    thread::affinityInit();
    logicThread.startThread();
    renderThread.startThread();
    uiThread.startThread();
    pollThread.reserveCores();
    thread::affinityFinalize();
    pollThread.startThread();
    uiThread.stopThread();
    logicThread.stopThread();
    renderThread.stopThread();
    logicThread.joinThread();
    renderThread.joinThread();
    uiThread.joinThread();
    vkManager.cleanup();
    thread::affinityShutdown();
    return 0;
}
