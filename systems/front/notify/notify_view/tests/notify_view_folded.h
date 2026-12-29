#ifndef SYSTEMS_FRONT_NOTIFY_NOTIFY_VIEW_TESTS_NOTIFY_VIEW_FOLDED_H
#define SYSTEMS_FRONT_NOTIFY_NOTIFY_VIEW_TESTS_NOTIFY_VIEW_FOLDED_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/front/notify/alerts/alerts.h"
#include "systems/front/shared/front_people/front_people.h"

typedef struct folded_raise {
    uint16_t kind;
    uint32_t number;
    int32_t night;
    int64_t amount;
    int64_t raised_utc;
    const char *title;
} folded_raise;

typedef struct folded_done {
    uint32_t notification;
    uint32_t person;
    int64_t done_utc;
    const char *note;
} folded_done;

__attribute__((warn_unused_result)) bool folded_open(void);
__attribute__((warn_unused_result)) bool folded_person(uint32_t number, const char *name);
__attribute__((warn_unused_result)) bool folded_opened(const folded_raise *raise);
__attribute__((warn_unused_result)) bool folded_closed(const folded_done *done);
__attribute__((warn_unused_result)) const alerts_list *folded_list(void);
__attribute__((warn_unused_result)) const front_people_people *folded_people(void);

#endif
