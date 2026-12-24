#include <stdlib.h>
#include <string.h>

#include "apps/desk/pages/tests/desk_pages_plan.h"
#include "lib/fmt/desksite/tests/desksite_fixture.h"
#include "systems/desk/work/run_rules/run_rules.h"

enum { FUZZ_SCREENS = 4, FUZZ_TEXT_MOST = 2048 };

static desk_pages_plan fuzz_loaded;
static _Alignas(8) unsigned char fuzz_event[DESK_PAGES_EVENT_MOST];
static char fuzz_text[FUZZ_TEXT_MOST];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void pages_fuzz_put(core_buf_t *out, const char *text, uint32_t number) {
    core_buf_put_str(out, core_str_from_cstr(text));
    core_buf_put_u64(out, number);
}

static bool pages_fuzz_plan(core_buf_t *out, const uint8_t *data, size_t size) {
    uint32_t opened = size > 1u ? data[1] % FUZZ_SCREENS : 0u;
    pages_fuzz_put(out, "deskplan local_form check_live 2\nhost form.test.example\nstart https://form.test.example/event/", opened);
    core_buf_put_str(out, core_str_from_cstr("\nsigned_in text \"Signed in\"\ncontrol title entry \"Title\"\n"));
    for (uint32_t idx = 0; idx < FUZZ_SCREENS; idx++) {
        pages_fuzz_put(out, "screen place_", idx);
        pages_fuzz_put(out, " /event/", idx);
        core_buf_put_str(out, core_str_from_cstr(((data[0] >> idx) & 1u) != 0u ? " title\n" : "\n"));
    }
    pages_fuzz_put(out, "step open place_", opened);
    core_buf_put_str(out, core_str_from_cstr(" 9000\n"));
    for (uint32_t idx = 0; idx < FUZZ_SCREENS; idx++) {
        pages_fuzz_put(out, "readback place_", idx);
        core_buf_put_str(out, core_str_from_cstr(" title\n"));
    }
    return ((data[0] >> opened) & 1u) != 0u;
}

static void pages_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static bool pages_fuzz_kept(void) {
    work_page_plan_loaded header;
    uint32_t len = desk_pages_event(&fuzz_loaded, fuzz_event);
    if (len < sizeof header) {
        return false;
    }
    memcpy(&header, fuzz_event, sizeof header);
    return run_page_plan_ok(&header, (ev_bytes){.bytes = fuzz_event + sizeof header, .len = len - (uint32_t)sizeof header});
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_buf_t out;
    desk_pages_error error;
    if (size == 0u || !core_buf_init(&out, fuzz_text, sizeof fuzz_text)) {
        return 0;
    }
    bool good = pages_fuzz_plan(&out, data, size);
    bool taken = desk_pages_load(&fuzz_loaded, core_buf_str(&out), desksite_fixture_example(), &error);
    pages_fuzz_require(!core_buf_overflow(&out));
    pages_fuzz_require(taken == good && taken == pages_fuzz_kept());
    pages_fuzz_require(taken || error.where == DESK_PAGES_EMPTY_SCREEN);
    if (desk_pages_load(&fuzz_loaded, (core_str_t){(const char *)data, size}, desksite_fixture_example(), &error)) {
        pages_fuzz_require(pages_fuzz_kept());
    }
    return 0;
}
