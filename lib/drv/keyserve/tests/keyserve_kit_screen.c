#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/keyserve/tests/keyserve_kit.h"

bool keyserve_kit_screen_refuses;
size_t keyserve_kit_screen_fill;
uint32_t keyserve_kit_screen_calls;
size_t keyserve_kit_screen_seen_len;
unsigned char keyserve_kit_screen_seen[KEYSERVE_KIT_LINES];

void keyserve_kit_screen_reset(void) {
    keyserve_kit_screen_refuses = false;
    keyserve_kit_screen_fill = 0;
    keyserve_kit_screen_calls = 0;
    keyserve_kit_screen_seen_len = 0;
    memset(keyserve_kit_screen_seen, 0, sizeof keyserve_kit_screen_seen);
}

static void keyserve_kit_screen_keep(const void *bytes, size_t len) {
    if (len > sizeof keyserve_kit_screen_seen - keyserve_kit_screen_seen_len) return;
    memcpy(keyserve_kit_screen_seen + keyserve_kit_screen_seen_len, bytes, len);
    keyserve_kit_screen_seen_len += len;
}

static void keyserve_kit_screen_record(const keyserve_view *view) {
    keyserve_kit_screen_calls++;
    keyserve_kit_screen_seen_len = 0;
    keyserve_kit_screen_keep(view, sizeof *view);
    keyserve_kit_screen_keep(view->email.ptr, view->email.len);
    keyserve_kit_screen_keep(view->run.ptr, view->run.len);
    keyserve_kit_screen_keep(view->rows, view->row_count * sizeof view->rows[0]);
}

static void keyserve_kit_screen_count(core_buf_t *text, const char *name, uint64_t count) {
    core_buf_put_str(text, core_str_from_cstr(name));
    core_buf_put_u64(text, count);
}

static void keyserve_kit_screen_row(core_buf_t *text, const keyserve_row *row) {
    keyserve_kit_screen_count(text, "row=", row->rule->number);
    keyserve_kit_screen_count(text, " found=", row->found ? 1u : 0u);
    keyserve_kit_screen_count(text, " set=", row->fact.set ? 1u : 0u);
    keyserve_kit_screen_count(text, " change=", row->fact.change);
    core_buf_put_char(text, '\n');
}

static void keyserve_kit_screen_tell(const keyserve_view *view, core_buf_t *text) {
    keyserve_kit_screen_count(text, "again=", view->again ? 1u : 0u);
    keyserve_kit_screen_count(text, " person=", view->person);
    core_buf_put_str(text, core_str_from_cstr(" email="));
    core_buf_put_str(text, view->email);
    core_buf_put_str(text, core_str_from_cstr(" run="));
    core_buf_put_str(text, view->run);
    core_buf_put_char(text, '\n');
    for (size_t index = 0; index < view->row_count; index++) keyserve_kit_screen_row(text, &view->rows[index]);
}

bool keyserve_kit_screen_write(const void *context, const keyserve_view *view, core_buf_t *text) {
    (void)context;
    keyserve_kit_screen_record(view);
    if (keyserve_kit_screen_fill > 0) {
        for (size_t index = 0; index < keyserve_kit_screen_fill; index++) core_buf_put_char(text, 'x');
    } else {
        keyserve_kit_screen_tell(view, text);
    }
    return !keyserve_kit_screen_refuses;
}
