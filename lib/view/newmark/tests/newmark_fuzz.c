#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/newmark/tests/newmark_kit.h"

enum { FUZZ_STEPS = 64, FUZZ_WAIT = 700, FUZZ_ACTIONS = 8 };

typedef struct fuzz_run {
    newmark_kit *kit;
    uint64_t now;
    uint32_t version;
    uint32_t reserved;
} fuzz_run;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void fuzz_page(fuzz_run *run, uint32_t value) {
    static const char *const places[] = {"search", "map", "runs", ""};
    if (value < 4) run->kit->changes[0].state = value;
    if (value >= 4) run->kit->drawn[0] = core_str_from_cstr(places[value - 4]);
}

static void fuzz_world(fuzz_run *run, uint32_t value) {
    newmark_change *change = &run->kit->changes[0];
    if (value < 8) fuzz_page(run, value);
    if (value == 8) run->kit->marks.busy = !run->kit->marks.busy;
    if (value == 9) change->elsewhere = core_str_from_cstr(change->elsewhere.len == 0 ? "https://factory.example/" : "");
    if (value == 10) run->kit->marks.person = run->kit->marks.person == NEWMARK_KIT_ASH ? 8 : NEWMARK_KIT_ASH;
    if (value == 11) change->reach = change->reach == 0 ? 10 : 0;
    if (value < 12) return;
    run->version++;
    memset(change->shown, (int)(run->version % 200) + 1, sizeof change->shown);
}

static void fuzz_record(const newmark_kit *kit, answerbar_told told, newmark_told answered) {
    const newmark_change *change = &kit->changes[0];
    if (answered != NEWMARK_GIVEN) {
        if (!newmark_kit_no_record(kit)) abort();
        return;
    }
    if (told != ANSWERBAR_GIVEN || change->state != NEWMARK_WAITS || change->elsewhere.len > 0) abort();
    if (kit->marks.person != NEWMARK_KIT_ASH || kit->record.person != NEWMARK_KIT_ASH) abort();
    if (memcmp(kit->record.shown, change->shown, sizeof change->shown) != 0) abort();
    if (memcmp(kit->record.shown, kit->given.shown, sizeof change->shown) != 0) abort();
}

static void fuzz_bar(fuzz_run *run, uint32_t value) {
    answerbar_told told = newmark_kit_bar(run->kit, value % 3 + 1, value >= 8, run->now);
    if (run->kit->marks.busy && told != ANSWERBAR_NOTHING) abort();
    fuzz_record(run->kit, told, newmark_kit_answer(run->kit));
}

static void fuzz_mark(const newmark_kit *kit) {
    const newmark_change *change = &kit->changes[0];
    bool sign = newmark_kit_sees(kit, "New for you");
    bool line = newmark_kit_sees(kit, "New for you: Search by place");
    bool waits = change->state == NEWMARK_WAITS && kit->marks.person == NEWMARK_KIT_ASH;
    if (sign && line) abort();
    if ((sign || line) != waits) abort();
    if (sign && !core_str_eq(kit->drawn[0], core_str_from_cstr("search"))) abort();
    if (kit->marks.person != NEWMARK_KIT_ASH && newmark_kit_says(kit, "newmark")) abort();
}

static void fuzz_step(fuzz_run *run, uint32_t action, uint32_t value) {
    if (action == 0) (void)newmark_kit_open(run->kit);
    if (action == 1) (void)newmark_kit_press(run->kit, "newmark.close", "{\"question\":\"77\"}");
    if (action == 2) (void)newmark_kit_keep(run->kit, value % 2 == 0 ? "It is slow" : "");
    if (action == 3 || action == 4) (void)newmark_kit_show(run->kit, run->now);
    if (action == 5 || action == 6) fuzz_bar(run, value);
    if (action == 7) fuzz_world(run, value);
}

static void fuzz_typed(const uint8_t *data, size_t size) {
    static newmark_press press;
    static a2ui_in_event_t event;
    static const char name[] = "newmark.keep";
    memset(&event, 0, sizeof event);
    event.kind = A2UI_IN_ACTION;
    memcpy(event.action.name, name, sizeof name - 1);
    event.action.name_len = sizeof name - 1;
    event.action.context = (a2ui_span_t){.offset = 0, .len = size};
    if (newmark_read(&event, (core_str_t){.ptr = (const char *)data, .len = size}, &press)) {
        if (press.question == 0 || press.typed_bytes > NEWMARK_TYPED_MAX) abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_run run = {.kit = newmark_kit_start()};
    fuzz_typed(data, size);
    for (size_t step = 0; step < size && step < FUZZ_STEPS; step++) {
        fuzz_step(&run, data[step] % FUZZ_ACTIONS, data[step] / 16);
        fuzz_mark(run.kit);
        run.now += FUZZ_WAIT;
    }
    return 0;
}
