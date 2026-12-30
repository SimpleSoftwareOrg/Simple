#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/keyserve/src/keyserve_internal.h"

static bool keyserve_view_row(const keyserve *driver, const keybook_rule *rule, keyserve_row *row) {
    secrets_key_rc looked;
    *row = (keyserve_row){.rule = rule, .found = false};
    looked = secrets_key_facts(driver->config.store, rule->number, &row->fact);
    row->found = looked == SECRETS_KEY_OK;
    return looked == SECRETS_KEY_OK || looked == SECRETS_KEY_E_ABSENT;
}

bool keyserve_view_write(keyserve *driver, const keyserve_slot *slot, core_buf_t *text) {
    const keyserve_screen *screen = &driver->config.screen;
    keyserve_view view = {.email = {.ptr = slot->email, .len = slot->email_len},
                          .run = {.ptr = driver->run, .len = sizeof driver->run},
                          .person = slot->person,
                          .again = slot->address.route == KEYSERVE_ROUTE_SCREEN_AGAIN,
                          .rows = driver->rows,
                          .row_count = driver->config.rule_count,
                          .room = driver->room,
                          .room_bytes = sizeof driver->room};
    if (view.row_count > KEYBOOK_KEYS) return false;
    for (size_t index = 0; index < view.row_count; index++) {
        if (!keyserve_view_row(driver, &driver->config.rules[index], &driver->rows[index])) return false;
    }
    return screen->write(screen->context, &view, text) && !core_buf_overflow(text);
}
