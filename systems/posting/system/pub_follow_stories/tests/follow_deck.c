#include "systems/posting/system/pub_follow_stories/tests/follow_moves.h"

typedef struct follow_part {
    follow_move move;
    uint32_t cards;
    const char *name;
} follow_part;

static const follow_part deck[FOLLOW_MOVES] = {
    {FOLLOW_MOVE_APPROVE, 11, "a person approves"},
    {FOLLOW_MOVE_EDIT, 3, "a person writes a text"},
    {FOLLOW_MOVE_EDIT_AND_APPROVE, 13, "a person writes a text and approves it"},
    {FOLLOW_MOVE_REJECT, 2, "a person rejects"},
    {FOLLOW_MOVE_WITHDRAW, 7, "a person withdraws"},
    {FOLLOW_MOVE_RESOLVE, 10, "a person looks and answers"},
    {FOLLOW_MOVE_RENAME, 8, "the event gets another name"},
    {FOLLOW_MOVE_CANCEL, 2, "the event is cancelled"},
    {FOLLOW_MOVE_HIDE, 2, "the event is hidden"},
    {FOLLOW_MOVE_PUBLISH, 9, "the event is published"},
    {FOLLOW_MOVE_REMOVE, 1, "the event is removed"},
    {FOLLOW_MOVE_ANSWER_DONE, 6, "answer: done"},
    {FOLLOW_MOVE_ANSWER_REFUSED, 4, "answer: refused"},
    {FOLLOW_MOVE_ANSWER_LOST_BUT_DONE, 3, "answer lost, it was done"},
    {FOLLOW_MOVE_ANSWER_LOST, 2, "answer lost, it was not done"},
    {FOLLOW_MOVE_ANSWER_LIMITED, 1, "answer: too many calls"},
    {FOLLOW_MOVE_MESSAGE_VANISHES, 1, "a message vanishes"},
    {FOLLOW_MOVE_SWITCH_OFF, 2, "the channel is switched off"},
    {FOLLOW_MOVE_SWITCH_ON, 3, "the channel is switched on"},
    {FOLLOW_MOVE_BY_HAND, 1, "the channel is worked by hand"},
    {FOLLOW_MOVE_BACK_TO_API, 3, "the channel goes back to the service"},
    {FOLLOW_MOVE_CANNOT_DELETE, 1, "the channel cannot delete any more"},
    {FOLLOW_MOVE_CAN_DELETE, 1, "the channel can delete again"},
    {FOLLOW_MOVE_OTHER_PLACE, 1, "the route names another place"},
    {FOLLOW_MOVE_USUAL_PLACE, 1, "the route names the usual place"},
    {FOLLOW_MOVE_RESTART, 2, "restart"},
};

follow_move follow_card(uint32_t number) {
    uint32_t left = number % FOLLOW_DECK;
    uint32_t part = 0;
    while (part + 1u < FOLLOW_MOVES && left >= deck[part].cards) {
        left -= deck[part].cards;
        part++;
    }
    return deck[part].move;
}

const char *follow_move_name(follow_move move) {
    return deck[move].name;
}
