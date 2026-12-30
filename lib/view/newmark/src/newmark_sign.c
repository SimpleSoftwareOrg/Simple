#include "lib/view/newmark/src/newmark_internal.h"

enum { QUOTES_BYTES = sizeof "\"\"" - 1 };

typedef struct sign_pen {
    newmark_sheet *sheet;
    a2ui_view_rc_t told;
    uint8_t reserved[4];
} sign_pen;

static void sign_begin(sign_pen *pen, core_str_t name, const char *type) {
    if (pen->told == A2UI_VIEW_OK) pen->told = a2ui_view_begin_component(pen->sheet->out, name, core_str_from_cstr(type));
}

static void sign_prop(sign_pen *pen, const char *key, const char *json) {
    if (pen->told != A2UI_VIEW_OK) return;
    pen->told = a2ui_view_prop_json(pen->sheet->out, pen->sheet->scratch, core_str_from_cstr(key), core_str_from_cstr(json));
}

static void sign_action(sign_pen *pen, uint64_t question) {
    core_buf_t line;
    if (!core_buf_init(&line, pen->sheet->line, sizeof pen->sheet->line)) return;
    newmark_put(&line, "{\"event\":{\"name\":\"newmark.open\",\"context\":{\"question\":\"");
    core_buf_put_u64(&line, question);
    newmark_put(&line, "\"}}}");
    sign_prop(pen, "action", core_buf_cstr(&line));
}

static void sign_words(sign_pen *pen, core_str_t name) {
    sign_begin(pen, name, "Badge");
    sign_prop(pen, "@catalogId", "\"io.github.simplesoftwareorg.jui.work.v1\"");
    sign_prop(pen, "text", "\"New for you\"");
    sign_prop(pen, "tone", "\"quiet\"");
}

a2ui_view_rc_t newmark_sign(const newmark_marks *marks, core_str_t place, const char *part, newmark_sheet *sheet) {
    const newmark_change *change = newmark_at(marks, place);
    sign_pen pen = {.sheet = sheet, .told = A2UI_VIEW_OK};
    core_buf_t words;
    if (change == NULL) return A2UI_VIEW_OK;
    if (!core_buf_init(&words, sheet->json, sizeof sheet->json)) return A2UI_VIEW_BAD_ARG;
    newmark_put(&words, "\"");
    newmark_put(&words, part);
    newmark_put(&words, "_words\"");
    sign_begin(&pen, core_str_from_cstr(part), "Button");
    sign_prop(&pen, "child", core_buf_cstr(&words));
    sign_prop(&pen, "variant", "\"borderless\"");
    sign_action(&pen, change->question);
    if (marks->busy) sign_prop(&pen, "@checks", "[{\"condition\":false,\"message\":\"Answer the question below first.\"}]");
    sign_words(&pen, (core_str_t){.ptr = sheet->json + 1, .len = core_buf_len(&words) - QUOTES_BYTES});
    return pen.told;
}
