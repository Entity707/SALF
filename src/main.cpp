#include <iostream>

#include "gameCore.h"
#include "util/log.h"

int main() {
#ifdef _WIN32
    SetEnvironmentVariableA("VK_LOADER_LAYERS_DISABLE", "~implicit~");
    SetEnvironmentVariableA("VK_LOADER_LAYERS_ALLOW", "*steam*,*nvidia*,*NV_present*,*amd*,*intel*,*mesa*");
#endif
    salf::util::initLoggers();
    auto* gameCore = new salf::GameCore();
    gameCore->startGame();
    return 0;
}
