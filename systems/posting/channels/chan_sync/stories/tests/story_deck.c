#include "systems/posting/channels/chan_sync/stories/tests/story_moves.h"

typedef struct deck_part {
    story_move move;
    uint32_t cards;
} deck_part;

static const deck_part deck[STORY_MOVES] = {
    {STORY_MOVE_POST, 8},
    {STORY_MOVE_OLD_POST, 3},
    {STORY_MOVE_MANY_POSTS, 2},
    {STORY_MOVE_SECOND_TEXT, 4},
    {STORY_MOVE_POST_AGAIN, 1},
    {STORY_MOVE_EDIT, 4},
    {STORY_MOVE_DELETE, 4},
    {STORY_MOVE_MANY_EDITS, 1},
    {STORY_MOVE_LEAVE, 3},
    {STORY_MOVE_ANSWER_OK, 6},
    {STORY_MOVE_ANSWER_REFUSED, 4},
    {STORY_MOVE_ANSWER_KEY_REFUSED, 3},
    {STORY_MOVE_ANSWER_LIMITED, 2},
    {STORY_MOVE_ANSWER_BUSY, 1},
    {STORY_MOVE_ANSWER_UNREACHABLE, 3},
    {STORY_MOVE_ANSWER_LOST_BUT_DONE, 5},
    {STORY_MOVE_ANSWER_LOST, 3},
    {STORY_MOVE_ANSWER_SERVER_FAULT, 2},
    {STORY_MOVE_ANSWER_NO_KEY, 1},
    {STORY_MOVE_ANSWER_STORE_LOCKED, 1},
    {STORY_MOVE_ANSWER_NOT_LISTED, 2},
    {STORY_MOVE_KEEPS_ON, 4},
    {STORY_MOVE_ANSWER_TWICE, 1},
    {STORY_MOVE_ANSWER_LATE, 1},
    {STORY_MOVE_RESTART_DONE, 2},
    {STORY_MOVE_RESTART_LOST, 2},
    {STORY_MOVE_SWITCH_ON, 3},
    {STORY_MOVE_SWITCH_OFF, 2},
    {STORY_MOVE_DISABLE, 1},
    {STORY_MOVE_ENABLE, 1},
    {STORY_MOVE_BY_HAND, 1},
    {STORY_MOVE_BACK_TO_NORMAL, 1},
    {STORY_MOVE_OTHER_SERVICE, 1},
    {STORY_MOVE_STORE_LOCKED, 1},
    {STORY_MOVE_STORE_OPEN, 1},
    {STORY_MOVE_CLOCK_BACK, 1},
    {STORY_MOVE_CLOCK_AHEAD, 1},
    {STORY_MOVE_PERSON_LOOKS, 1},
    {STORY_MOVE_PERSON_POSTS, 1},
    {STORY_MOVE_PERSON_TAKES, 1},
};

story_move story_card(uint32_t number) {
    uint32_t left = number % STORY_DECK;
    uint32_t part = 0;
    while (part + 1u < STORY_MOVES && left >= deck[part].cards) {
        left -= deck[part].cards;
        part++;
    }
    return deck[part].move;
}
