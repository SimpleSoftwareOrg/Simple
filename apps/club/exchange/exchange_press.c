#include "apps/club/exchange/exchange_press.h"

#include "systems/front/system/front_press.h"

enum { PRESS_AT_MONEY = 2, PRESS_AT_FRONT = 4, PRESS_AT_HOUSE = 6, PRESS_AT_POSTING = 7 };

enum { TOOL_READ = 12, TOOL_APPROVE = 3, TOOL_SCHEDULE = 7, TOOL_DONE = 1, TOOL_INCOME = 11, TOOL_COST = 20 };

const press_state exchange_press_initial = {
    .settings = {.row_count = EXCHANGE_PRESS_RULES, .book_cap = FRONT_PRESS_BOOK, .open_cap = FRONT_PRESS_OPEN,
                 .timeout_s = PRESS_DEFAULT_TIMEOUT_S,
                 .rows = {{.address = {PRESS_AT_HOUSE, 1}, .family = FRONT_PRESS_KNOWHOW, .action = FRONT_PRESS_KNOWHOW_READ,
                           .tool = TOOL_READ, .at_once = 1},
                          {.address = {PRESS_AT_POSTING, 1}, .family = FRONT_PRESS_POSTING, .action = FRONT_PRESS_POSTING_APPROVE,
                           .tool = TOOL_APPROVE},
                          {.address = {PRESS_AT_POSTING, 1}, .family = FRONT_PRESS_POSTING, .action = FRONT_PRESS_POSTING_SCHEDULE,
                           .tool = TOOL_SCHEDULE},
                          {.address = {PRESS_AT_FRONT, 1}, .family = FRONT_PRESS_NOTIFICATIONS,
                           .action = FRONT_PRESS_NOTIFICATIONS_DONE, .tool = TOOL_DONE},
                          {.address = {PRESS_AT_MONEY, 1}, .family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_SET_INCOME,
                           .tool = TOOL_INCOME},
                          {.address = {PRESS_AT_MONEY, 1}, .family = FRONT_PRESS_MONEY, .action = FRONT_PRESS_MONEY_SET_COST,
                           .tool = TOOL_COST}}},
    .book = {.book_cap = FRONT_PRESS_BOOK, .open_cap = FRONT_PRESS_OPEN, .timeout_s = PRESS_DEFAULT_TIMEOUT_S}};
