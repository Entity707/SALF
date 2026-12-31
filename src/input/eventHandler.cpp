#include "eventHandler.h"
#include "frozen/unordered_map.h"
#include <cstdint>
#include "SDL3/SDL_events.h"
#include "SDL3/SDL_events.h"
#include "SDL3/SDL_events.h"
#include "SDL3/SDL_events.h"
#include "SDL3/SDL_events.h"
#include <cstdint>

#include "threads/thread.h"
#include "threads/threadProfiler.h"


namespace {
    //defined at compile time, will be extended as functionality increases
    constexpr auto eventToActionMap = frozen::make_unordered_map<uint32_t, salf::input::Action>({
        {SDL_EVENT_QUIT, salf::input::Action::QUIT}
    });

    uint16_t generateTags(const SDL_Event& event) {
        switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
            return salf::input::KEYBOARD_INPUT | salf::input::DOWN;
        case SDL_EVENT_KEY_UP:
            return salf::input::KEYBOARD_INPUT | salf::input::UP;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            return salf::input::MOUSE_INPUT | salf::input::DOWN;
        case SDL_EVENT_MOUSE_BUTTON_UP:
            return salf::input::MOUSE_INPUT | salf::input::UP;
        case SDL_EVENT_MOUSE_MOTION:
            return salf::input::MOUSE_INPUT;

        case SDL_EVENT_MOUSE_WHEEL: {
            uint16_t mask = salf::input::MOUSE_INPUT;
            if (event.wheel.y != 0.0f) mask |= salf::input::SCROLL_VERTICAL;
            if (event.wheel.x != 0.0f) mask |= salf::input::SCROLL_HORIZONTAL;
            return mask;
        }

        default:
            return 0;
        }
    }

    uint32_t generateButton(const SDL_Event& event) {
        switch (event.type) {
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            return event.key.key;

        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            return (event.button.button);

        case SDL_EVENT_MOUSE_WHEEL: {
            int32_t delta = event.wheel.integer_y != 0 ? event.wheel.integer_y : event.wheel.integer_x;
            return static_cast<uint32_t>(delta);
        }

        default:
            return 0;
        }
    }
}

salf::input::EventHandler salf::input::EventHandler::eventHandler;

void salf::input::EventHandler::handleEvent(const SDL_Event& event) {
    Input input{shift, control, alt, super, x, y, generateButton(event), generateTags(event)};
    Action action = Action::NONE;

    if (auto eventIterator = eventToActionMap.find(event.type); eventIterator != eventToActionMap.end()) {
        action = eventIterator->second;
    } else if (auto inputIterator = inputToActionMap.find(input); inputIterator != inputToActionMap.end()) {
        action = inputIterator->second;
    }

    eventQueue.enqueue(Event{action, input, {}});
}

void salf::input::EventHandler::waitAndPoll(thread::ThreadProfiler& threadProfiler) {
    SDL_Event event;
    if (SDL_WaitEventTimeout(&event, 10)) {
        int64_t startTime = thread::detail::getTime();
        handleEvent(event);
        threadProfiler.submitPollData(thread::PollRateData{startTime, thread::detail::getTime()});
        while (SDL_PollEvent(&event)) {
            startTime = thread::detail::getTime();
            handleEvent(event);
            threadProfiler.submitPollData(thread::PollRateData{startTime, thread::detail::getTime()});
        }
    }
}

void salf::input::EventHandler::tick() {
    events.clear();

    while (Event* event = eventQueue.peek()) {
        events.emplace_back(*event);
        eventQueue.pop();
    }
}
