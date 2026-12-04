#pragma once
#include "SDL3/SDL_events.h"
#include "moodyCamel/readerwriterqueue.h"
#include "frozen/unordered_map.h"
#include "absl/container/flat_hash_map.h"

namespace salf::input {

    constexpr uint16_t KEYBOARD_INPUT = 1U<<0;
    constexpr uint16_t MOUSE_INPUT = 1U<<1;


    //see https://wiki.libsdl.org/SDL3/SDL_EventType
    enum class Action {
        QUIT,
        KEY_DOWN,
        KEY_UP,
        MOUSE_MOVE,
        MOUSE_DOWN,
        MOUSE_UP,
        MOUSE_SCROLL
    };
    //TODO: use frozen hash map

    constexpr frozen::unordered_map<SDL_EventType, Action> eventToActionMap = new absl::flat_hash_map<SDL_EventType, Action>();


    struct Input {
        bool shift;
        bool control;
        bool alt;
        bool super;
        float x;
        float y;
        uint32_t button;
        uint16_t tags;

        template<typename Hash>
        friend Hash AbslHashValue(Hash hash, const Input &input) {
            return Hash::combine(std::move(hash), input.shift, input.control, input.alt, input.super, input.x, input.y,
                              input.button, input.tags);
        }
    };

    struct Event {
        // SDL_Event event;
        Action action;
        Input input;
    };



    namespace detail {
    }
}

class InputHandler {
public:
    void tick();//call this per tick

    void poll();//call this on a thread with sdl wait event timeout

    InputHandler() {
        eventQueue = new moodycamel::ReaderWriterQueue<salf::input::Event>();
        inputToActionMap = new absl::flat_hash_map<salf::input::Input, salf::input::Action>();
    }

private:
    bool shift = false;
    bool control = false;
    bool alt = false;
    bool super = false;
    float x = 0.0f;
    float y = 0.0f;
    moodycamel::ReaderWriterQueue<salf::input::Event> *eventQueue;
    absl::flat_hash_map<salf::input::Input, salf::input::Action> *inputToActionMap;
};
