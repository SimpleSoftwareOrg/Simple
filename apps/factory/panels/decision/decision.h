#ifndef APPS_FACTORY_PANELS_DECISION_DECISION_H
#define APPS_FACTORY_PANELS_DECISION_DECISION_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/factory/panels/parts/parts.h"
#include "lib/view/answerbar/answerbar.h"

enum {
    DECISION_PARTS = 1 + PARTS_HEAD + 10 + 1 + PANEL_GUARDED_MOST + 1 + 1 + PARTS_QUESTION,
    DECISION_NOTE_MOST = 2048,
    DECISION_FOLLOWS_ROOM = ANSWERBAR_FOLLOWS_MAX + 1,
    DECISION_SENTENCE_MOST = 96
};

typedef enum decision_action {
    DECISION_ACTION_NONE = 0,
    DECISION_PUBLISH = 1,
    DECISION_RETRY,
    DECISION_SEND_BACK,
    DECISION_DISCARD
} decision_action;

typedef enum decision_told {
    DECISION_REFUSED = 0,
    DECISION_OPEN_QUESTION,
    DECISION_ORDERED
} decision_told;

typedef struct decision_words {
    char publish[DECISION_FOLLOWS_ROOM];
    char retry[DECISION_FOLLOWS_ROOM];
    char send_back[DECISION_FOLLOWS_ROOM];
    char discard[DECISION_FOLLOWS_ROOM];
} decision_words;

typedef struct decision_press {
    uint64_t run;
    uint8_t digest[PANEL_DIGEST_BYTES];
    core_str_t note;
    decision_action action;
    bool agreed;
    uint8_t reserved[3];
} decision_press;

typedef struct decision_order {
    uint64_t run;
    uint8_t digest[PANEL_DIGEST_BYTES];
    core_str_t note;
    decision_action action;
    uint64_t extra;
    char sentence[DECISION_SENTENCE_MOST];
} decision_order;

__attribute__((warn_unused_result)) uint32_t decision_draw(panels_pen *pen, const void *facts);
__attribute__((warn_unused_result)) bool decision_answers(const decision_facts *facts, decision_words *room, answerbar_decision *decision);
__attribute__((warn_unused_result)) decision_told decision_take(const decision_facts *now, const decision_press *press, decision_order *order);

#endif
