#pragma once
#include "SDL3/SDL_events.h"
#include "moodyCamel/readerwriterqueue.h"
#include "frozen/unordered_map.h"
#include "absl/container/flat_hash_map.h"
#include "threads/concurrency.h"
#include "threads/threadProfiler.h"

namespace salf::input {
    struct Input;

    constexpr uint16_t KEYBOARD_INPUT = 1U << 0;
    constexpr uint16_t MOUSE_INPUT = 1U << 1;
    constexpr uint16_t DOWN = 1U << 2;
    constexpr uint16_t UP = 1U << 3;
    constexpr uint16_t SCROLL_VERTICAL = 1U << 4;
    constexpr uint16_t SCROLL_HORIZONTAL = 1U << 5;

    //see https://wiki.libsdl.org/SDL3/SDL_EventType
    enum class Action {
        NONE,
        QUIT,
        KEY_DOWN,
        KEY_UP,
        MOUSE_MOVE,
        MOUSE_DOWN,
        MOUSE_UP,
        MOUSE_SCROLL
    };

    enum class EventDataType {
        NONE
    };


    struct Input {
        bool shift;
        bool control;
        bool alt;
        bool super;
        float x;
        float y;
        uint32_t button;
        uint16_t tags;

        //make sure these 2 match
        template <typename Hash>
        friend Hash AbslHashValue(Hash hash, const Input& input) {
            return Hash::combine(std::move(hash), input.shift, input.control, input.alt, input.super, input.button,
                                 input.tags);
        }

        bool operator==(const Input& other) const {
            return shift == other.shift &&
                control == other.control &&
                alt == other.alt &&
                super == other.super &&
                button == other.button &&
                tags == other.tags;
        }
    };

    struct Event {
        Action action;
        Input input;

        union {
            struct {
                EventDataType type = EventDataType::NONE;
            } none;
        } data;
    };


    class EventHandler {
    public:
        void tick();

        void waitAndPoll(thread::ThreadProfiler& threadProfiler);

        static EventHandler& getInstance() {
            return eventHandler;
        }

    private:
        explicit EventHandler() = default;
        void handleEvent(const SDL_Event& event);
        static EventHandler eventHandler;
        std::vector<Event> events;
        bool shift = false;
        bool control = false;
        bool alt = false;
        bool super = false;
        float x = 0.0f;
        float y = 0.0f;
        thread::SPSC<Event> eventQueue;
        absl::flat_hash_map<Input, Action> inputToActionMap;

        //for game inputs, a vector of uint16t representing unit id's
        //stuff like unit selection is handled on the render thread as inputs happen
        //inside event theres data union, and the ones that have to do with certain units, put the offset and counts, and an isResource bool
        //works becuase of unit view and resource view
    };
}
