#include "systems/front/system/front_press.h"

enum { PRESS_AT_FRONT = 4, PRESS_AT_HOUSE = 6, PRESS_AT_POSTING = 7 };

const front_press_name front_press_names[FRONT_PRESS_RULES] = {
    {FRONT_PRESS_KNOWHOW, FRONT_PRESS_KNOWHOW_READ, "knowhow.read", "mark_knowhow_read"},
    {FRONT_PRESS_POSTING, FRONT_PRESS_POSTING_APPROVE, "posting.approve", "posting_approve"},
    {FRONT_PRESS_POSTING, FRONT_PRESS_POSTING_SCHEDULE, "posting.schedule", "posting_schedule"},
    {FRONT_PRESS_NOTIFICATIONS, FRONT_PRESS_NOTIFICATIONS_DONE, "notifications.mark_done", "mark_notification_done"}};

const press_state front_press_initial = {
    .settings = {.row_count = FRONT_PRESS_RULES, .book_cap = FRONT_PRESS_BOOK, .open_cap = FRONT_PRESS_OPEN,
                 .timeout_s = PRESS_DEFAULT_TIMEOUT_S,
                 .rows = {{.address = {PRESS_AT_HOUSE, 1}, .family = FRONT_PRESS_KNOWHOW, .action = FRONT_PRESS_KNOWHOW_READ,
                           .tool = 12, .at_once = 1},
                          {.address = {PRESS_AT_POSTING, 1}, .family = FRONT_PRESS_POSTING, .action = FRONT_PRESS_POSTING_APPROVE,
                           .tool = 3},
                          {.address = {PRESS_AT_POSTING, 1}, .family = FRONT_PRESS_POSTING, .action = FRONT_PRESS_POSTING_SCHEDULE,
                           .tool = 7},
                          {.address = {PRESS_AT_FRONT, 1}, .family = FRONT_PRESS_NOTIFICATIONS,
                           .action = FRONT_PRESS_NOTIFICATIONS_DONE, .tool = 1}}},
    .book = {.book_cap = FRONT_PRESS_BOOK, .open_cap = FRONT_PRESS_OPEN, .timeout_s = PRESS_DEFAULT_TIMEOUT_S}};
