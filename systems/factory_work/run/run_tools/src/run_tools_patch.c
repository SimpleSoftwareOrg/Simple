#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "systems/factory_work/run/patch_page/patch_page.h"
#include "systems/factory_work/run/run_tools/src/run_tools_glue.h"

enum { TOOLS_PATCH_HEAD = 512 };

_Static_assert(RUN_TOOLS_PART_BYTES + TOOLS_PATCH_HEAD < RUN_TOOLS_TEXT_BYTES, "a part and its head fit the text");

typedef struct tools_part {
    const ev_view *view;
    const run_show_read *event;
    core_buf_t *text;
    char *room;
} tools_part;

static void say_name(const ev_view *view, uint64_t run_id, core_buf_t *text) {
    const run_ledger_row *row = run_ledger_find(run_tools_read_ledger(view), run_id);
    if (!run_ledger_can(row, RUN_VERB_PUBLISH)) return;
    run_tools_put(text, "\npull request title: ");
    run_tools_say_title(text, run_tools_read_issues(view), row->issue);
}

static void say_head(core_buf_t *text, const run_show_read *event, const patch_page *page) {
    run_tools_put_number(text, "run ", event->run_id, ": patch ");
    run_tools_put_hash(text, event->hash);
    run_tools_put_number(text, ", ", event->bytes, " bytes, part ");
    run_tools_put_number(text, "", (uint64_t)event->part + 1u, " of ");
    run_tools_put_number(text, "", page->parts, "");
}

static void say_places(core_buf_t *text, const patch_page *page) {
    run_tools_put(text, "\n");
    if (page->marked == 0u) return;
    run_tools_say_marked(text, page->marked, page->lines);
    run_tools_put(text, "\n");
}

static uint8_t say_part(const tools_part *asked, core_str_t patch) {
    const run_show_read *event = asked->event;
    core_buf_t *text = asked->text;
    const patch_page_ask ask = {.part = event->part, .width = RUN_TOOLS_PART_WIDTH, .bytes = RUN_TOOLS_PART_BYTES, .rows = RUN_TOOLS_PART_ROWS};
    core_buf_t rows;
    patch_page page;
    (void)core_buf_init(&rows, asked->room, RUN_TOOLS_PART_BYTES + 1u);
    page = patch_page_write(&rows, patch, &ask);
    if (event->part >= page.parts) {
        run_tools_put_number(text, "run ", event->run_id, ": the patch has ");
        run_tools_put_number(text, "", page.parts, page.parts == 1u ? " part" : " parts");
        return 1;
    }
    say_head(text, event, &page);
    say_name(asked->view, event->run_id, text);
    say_places(text, &page);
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
    tools_part asked;
    uint8_t is_error;
    (void)head;
    if (event->source != RUN_SOURCE_TOOL || event->what != RUN_SHOW_PATCH || scratch == NULL || scratch_bytes < sizeof *scratch) return;
    (void)core_buf_init(&text, scratch->text, sizeof scratch->text);
    bytes = ev_view_blob(view, event->hash, &len);
    asked = (tools_part){.view = view, .event = event, .text = &text, .room = (char *)scratch->arena};
    if (bytes == NULL || len != event->bytes) is_error = say_lost(&text, event);
    else is_error = say_part(&asked, (core_str_t){(const char *)bytes, len});
    run_tools_reply(out, event->conn, core_buf_str(&text), is_error);
}
