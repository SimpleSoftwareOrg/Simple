#include "apps/desk/handover/desk_handover.h"
#include "lib/test/ctest/ctest.h"

static desk_handover_todo step(desk_handover *state, uint64_t asked, bool held, bool running) {
    desk_handover_seen seen = {.asked = asked, .held = held, .running = running};
    return desk_handover_next(state, &seen);
}

static desk_handover_todo step_locked(desk_handover *state, uint64_t asked, bool held) {
    desk_handover_seen seen = {.asked = asked, .held = held, .locked = true};
    return desk_handover_next(state, &seen);
}

static void t_key_held_at_the_request(ctest_t *test) {
    desk_handover state = {0};
    desk_handover_todo todo = step(&state, 7u, true, false);
    CTEST_EXPECT(test, todo.hold && todo.drop_queued && todo.release && todo.say_up == 0u);
    todo = step(&state, 7u, true, true);
    CTEST_EXPECT(test, todo.hold && todo.release && todo.say_up == 0u);
    todo = step(&state, 7u, false, false);
    CTEST_EXPECT(test, todo.hold && !todo.release && todo.say_up == 7u);
    todo = step(&state, 7u, false, false);
    CTEST_EXPECT(test, todo.hold && !todo.release && todo.say_up == 0u);
    todo = step_locked(&state, 7u, true);
    CTEST_EXPECT(test, todo.hold && !todo.release && todo.say_up == 0u && !todo.drop_queued);
}

static void t_desk_dead_at_the_request(ctest_t *test) {
    CTEST_EXPECT(test, desk_handover_wait(7u, 0u, 0u) == DESK_CONSOLE_WAIT);
    CTEST_EXPECT(test, desk_handover_wait(7u, 0u, DESK_HANDOVER_WAIT_MS - 1u) == DESK_CONSOLE_WAIT);
    CTEST_EXPECT(test, desk_handover_wait(7u, 0u, DESK_HANDOVER_WAIT_MS) == DESK_CONSOLE_RELEASE_AND_TAKE);
    CTEST_EXPECT(test, desk_handover_wait(7u, 6u, 100u) == DESK_CONSOLE_WAIT);
    CTEST_EXPECT(test, desk_handover_wait(7u, 7u, 100u) == DESK_CONSOLE_TAKE);
    CTEST_EXPECT(test, desk_handover_wait(7u, 7u, DESK_HANDOVER_WAIT_MS) == DESK_CONSOLE_TAKE);
    CTEST_EXPECT(test, desk_handover_wait(0u, 0u, 100u) == DESK_CONSOLE_WAIT);
}

static void t_request_in_the_middle_of_a_word(ctest_t *test) {
    desk_handover state = {0};
    desk_handover_todo todo = step(&state, 0u, false, true);
    CTEST_EXPECT(test, !todo.hold && !todo.drop_queued && !todo.release && todo.say_up == 0u);
    todo = step(&state, 3u, false, true);
    CTEST_EXPECT(test, todo.hold && todo.drop_queued && !todo.release && todo.say_up == 0u);
    todo = step(&state, 3u, true, false);
    CTEST_EXPECT(test, todo.hold && !todo.drop_queued && todo.release && todo.say_up == 0u);
    todo = step(&state, 3u, false, false);
    CTEST_EXPECT(test, todo.hold && todo.say_up == 3u);
    todo = step(&state, 0u, false, false);
    CTEST_EXPECT(test, !todo.hold && !todo.release && todo.say_up == 0u);
}

static void t_two_requests(ctest_t *test) {
    desk_handover state = {0};
    desk_handover_todo todo = step(&state, 4u, false, false);
    CTEST_EXPECT(test, todo.say_up == 4u && todo.hold);
    todo = step(&state, 5u, false, false);
    CTEST_EXPECT(test, todo.say_up == 5u && todo.hold);
    todo = step_locked(&state, 5u, false);
    CTEST_EXPECT(test, todo.hold && todo.say_up == 0u);
    todo = step_locked(&state, 6u, true);
    CTEST_EXPECT(test, todo.hold && todo.say_up == 0u && !todo.release);
    todo = step(&state, 6u, true, false);
    CTEST_EXPECT(test, todo.hold && todo.release && todo.say_up == 0u);
    todo = step(&state, 0u, false, false);
    CTEST_EXPECT(test, !todo.hold);
}

CTEST_SUITE("desk_handover", {"key_held_at_the_request", t_key_held_at_the_request},
            {"desk_dead_at_the_request", t_desk_dead_at_the_request},
            {"request_in_the_middle_of_a_word", t_request_in_the_middle_of_a_word},
            {"two_requests", t_two_requests})
