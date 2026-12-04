#include "inputHandler.h"

#include <numbers>

#include "glm/gtc/constants.hpp"

void InputHandler::poll() {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL) {

        }
        salf::input::Input input{shift, control, alt, super, x, y, event.};
        eventQueue->enqueue(salf::input::Event{});
    }
}
