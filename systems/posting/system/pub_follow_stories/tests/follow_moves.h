#ifndef SYSTEMS_POSTING_SYSTEM_PUB_FOLLOW_STORIES_TESTS_FOLLOW_MOVES_H
#define SYSTEMS_POSTING_SYSTEM_PUB_FOLLOW_STORIES_TESTS_FOLLOW_MOVES_H

#include <stdint.h>

typedef enum follow_move {
    FOLLOW_MOVE_APPROVE = 0,
    FOLLOW_MOVE_EDIT,
    FOLLOW_MOVE_EDIT_AND_APPROVE,
    FOLLOW_MOVE_REJECT,
    FOLLOW_MOVE_WITHDRAW,
    FOLLOW_MOVE_RESOLVE,
    FOLLOW_MOVE_RENAME,
    FOLLOW_MOVE_CANCEL,
    FOLLOW_MOVE_HIDE,
    FOLLOW_MOVE_PUBLISH,
    FOLLOW_MOVE_REMOVE,
    FOLLOW_MOVE_ANSWER_DONE,
    FOLLOW_MOVE_ANSWER_REFUSED,
    FOLLOW_MOVE_ANSWER_LOST_BUT_DONE,
    FOLLOW_MOVE_ANSWER_LOST,
    FOLLOW_MOVE_ANSWER_LIMITED,
    FOLLOW_MOVE_MESSAGE_VANISHES,
    FOLLOW_MOVE_SWITCH_OFF,
    FOLLOW_MOVE_SWITCH_ON,
    FOLLOW_MOVE_BY_HAND,
    FOLLOW_MOVE_BACK_TO_API,
    FOLLOW_MOVE_CANNOT_DELETE,
    FOLLOW_MOVE_CAN_DELETE,
    FOLLOW_MOVE_OTHER_PLACE,
    FOLLOW_MOVE_USUAL_PLACE,
    FOLLOW_MOVE_RESTART,
    FOLLOW_MOVES
} follow_move;

enum { FOLLOW_DECK = 100 };

__attribute__((warn_unused_result)) follow_move follow_card(uint32_t number);
__attribute__((warn_unused_result)) follow_move follow_useful_card(uint32_t number);
void follow_play(follow_move move);
void follow_go_online(void);
__attribute__((warn_unused_result)) const char *follow_move_name(follow_move move);

#endif
