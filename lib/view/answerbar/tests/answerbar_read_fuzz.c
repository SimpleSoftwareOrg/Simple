#include <stdlib.h>
#include <string.h>

#include "lib/view/answerbar/tests/answerbar_page_kit.h"

enum { FUZZ_HEAD = 4, FUZZ_ROOM = 96, FUZZ_SLOT = 43, FUZZ_REMARKS = 45, FUZZ_SOURCES = 7, FUZZ_BEYOND = 200 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static a2ui_in_event_t fuzz_event;

static void fuzz_require(bool holds) {
    if (!holds) abort();
}

static void fuzz_source(uint32_t pick) {
    static const char *const sources[FUZZ_SOURCES] = {"answerbar_main",     "answerbar_choose_1", "answerbar_choose_2", "answerbar_choose_3",
                                                      "answerbar_choose_4", "answerbar_choose_5", "m1_answerbar_main"};
    const char *source = sources[pick % FUZZ_SOURCES];
    const char *name = pick % FUZZ_SOURCES == 0 ? "answerbar.give" : "answerbar.choose";
    memcpy(fuzz_event.action.source_component_id, source, strlen(source));
    fuzz_event.action.source_component_id_len = strlen(source);
    memcpy(fuzz_event.action.name, name, strlen(name));
    fuzz_event.action.name_len = strlen(name);
}

static void fuzz_judge(bool good, uint32_t pick, const answerbar_press *press) {
    if (!good) {
        fuzz_require(press->slot == 0 && press->remarks == 0 && !press->gives);
        return;
    }
    fuzz_require(press->remarks <= ANSWERBAR_COUNT_MAX && pick != FUZZ_SOURCES - 1);
    fuzz_require(press->gives == (pick == 0));
    fuzz_require(press->gives || press->slot == pick);
}

static size_t fuzz_line(char *line, const uint8_t *data, size_t size) {
    static const char whole[] = "{\"shown\":\"000102030405060708090a0b0c0d0eff.1.000\"}";
    memset(line, ' ', FUZZ_ROOM);
    memcpy(line, whole, sizeof whole - 1);
    line[FUZZ_SLOT] = "0123456789"[data[2] % 10u];
    line[FUZZ_REMARKS] = "0123456789"[data[3] % 10u];
    for (size_t place = FUZZ_HEAD; place + 1 < size; place += 2) memcpy(line + data[place] % (sizeof whole + 2), data + place + 1, 1);
    return sizeof whole - 1;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char line[FUZZ_ROOM];
    answerbar_press press = {.slot = 9, .gives = true};
    if (size < FUZZ_HEAD) return 0;
    memset(&fuzz_event, 0, sizeof fuzz_event);
    size_t bytes = fuzz_line(line, data, size);
    size_t beyond = data[1] >= FUZZ_BEYOND ? 1 : 0;
    fuzz_source(data[0]);
    fuzz_event.kind = A2UI_IN_ACTION;
    fuzz_event.action.context.len = bytes + beyond;
    bool good = answerbar_read(&fuzz_event, (core_str_t){.ptr = line, .len = bytes}, &press);
    fuzz_require(!good || beyond == 0);
    fuzz_require(good || beyond == 1 || size > FUZZ_HEAD || data[3] % 10u == 0 || data[0] % FUZZ_SOURCES != 0);
    fuzz_judge(good, data[0] % FUZZ_SOURCES, &press);
    return 0;
}
