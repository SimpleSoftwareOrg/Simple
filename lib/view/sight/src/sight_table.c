#include "lib/view/sight/sight.h"

static const sight_row g_rows[SIGHT_ROWS] = {
    {SIGHT_WORK, {{SIGHT_ALWAYS, 0}, {SIGHT_OWN | SIGHT_SHARED, 0}, {SIGHT_OF_TASK, 0}}},
    {SIGHT_VERSION, {{SIGHT_ALWAYS, 0}, {SIGHT_MAY_USE, 0}, {SIGHT_ALWAYS, 0}}},
    {SIGHT_ACCOUNT, {{SIGHT_OWN, SIGHT_ALWAYS}, {SIGHT_OWN, 0}, {0, 0}}},
    {SIGHT_MACHINE, {{SIGHT_ALWAYS, 0}, {0, 0}, {0, SIGHT_ALWAYS}}},
    {SIGHT_PERSON, {{SIGHT_ALWAYS, 0}, {SIGHT_OWN, 0}, {0, 0}}},
    {SIGHT_KEY_NAME, {{SIGHT_ALWAYS, 0}, {0, 0}, {SIGHT_OF_TASK, 0}}},
    {SIGHT_CONTENT, {{SIGHT_WITH_REASON, SIGHT_ALWAYS}, {0, 0}, {0, SIGHT_ALWAYS}}},
    {SIGHT_REPORT, {{SIGHT_ALWAYS, 0}, {SIGHT_OWN, 0}, {0, 0}}},
    {SIGHT_TEAM_DOCUMENT, {{SIGHT_ALWAYS, 0}, {SIGHT_OF_PROJECT, 0}, {SIGHT_OF_PROJECT, 0}}},
    {SIGHT_OWNER_DOCUMENT, {{SIGHT_ALWAYS, 0}, {0, 0}, {0, 0}}},
};

const sight_table sight_first = {.rows = g_rows, .count = SIGHT_ROWS};
