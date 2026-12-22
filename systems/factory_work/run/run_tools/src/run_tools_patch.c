#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "systems/factory_work/run/patch_page/patch_page.h"
#include "systems/factory_work/run/run_tools/src/run_tools_glue.h"

enum { TOOLS_PATCH_HEAD = 512 };

_Static_assert(RUN_TOOLS_PART_BYTES + TOOLS_PATCH_HEAD < RUN_TOOLS_TEXT_BYTES, "a part and its head fit the text");

static void say_head(core_buf_t *text, const run_show_read *event, const patch_page *page) {
    run_tools_put_number(text, "run ", event->run_id, ": patch ");
    run_tools_put_hash(text, event->hash);
    run_tools_put_number(text, ", ", event->bytes, " bytes, part ");
    run_tools_put_number(text, "", (uint64_t)event->part + 1u, " of ");
    run_tools_put_number(text, "", page->parts, "");
    if (page->hidden > 0u) {
        run_tools_put_number(text, "\n", page->hidden, "");
        run_tools_put(text, page->hidden == 1u ? " place in this part is hidden by stars: it looks like a key or a path of this machine"
                                               : " places in this part are hidden by stars: they look like keys or paths of this machine");
    }
    run_tools_put(text, "\n");
}

static uint8_t say_part(core_buf_t *text, const run_show_read *event, core_str_t patch, char *room) {
    const patch_page_ask ask = {.part = event->part, .width = RUN_TOOLS_PART_WIDTH, .bytes = RUN_TOOLS_PART_BYTES, .rows = RUN_TOOLS_PART_ROWS};
    core_buf_t rows;
    patch_page page;
    (void)core_buf_init(&rows, room, RUN_TOOLS_PART_BYTES + 1u);
    page = patch_page_write(&rows, patch, &ask);
    if (event->part >= page.parts) {
        run_tools_put_number(text, "run ", event->run_id, ": the patch has ");
        run_tools_put_number(text, "", page.parts, page.parts == 1u ? " part" : " parts");
        return 1;
    }
    say_head(text, event, &page);
    core_buf_put_str(text, core_buf_str(&rows));
    return 0;
}

static uint8_t say_lost(core_buf_t *text, const run_show_read *event) {
    run_tools_put_number(text, "run ", event->run_id, ": the stored patch is missing or does not match the hash ");
    run_tools_put_hash(text, event->hash);
    run_tools_put(text, ", so its text is not shown; do not publish it");
    return 1;
}

void run_tools_on_show_read(const ev_view *view, const ev_head *head, const run_show_read *event, ev_out *out) {
    uint32_t scratch_bytes = 0;
    uint32_t len = 0;
    run_tools_scratch *scratch = ev_scratch(out, &scratch_bytes);
    const unsigned char *bytes;
    core_buf_t text;
    uint8_t is_error;
    (void)head;
    if (event->source != RUN_SOURCE_TOOL || event->what != RUN_SHOW_PATCH || scratch == NULL || scratch_bytes < sizeof *scratch) return;
    (void)core_buf_init(&text, scratch->text, sizeof scratch->text);
    bytes = ev_view_blob(view, event->hash, &len);
    if (bytes == NULL || len != event->bytes) is_error = say_lost(&text, event);
    else is_error = say_part(&text, event, (core_str_t){(const char *)bytes, len}, (char *)scratch->arena);
    run_tools_reply(out, event->conn, core_buf_str(&text), is_error);
}
