#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/alarmline/alarmline.h"

enum {
    BUILT_MOST = 6,
    CHOICES = 3,
    BYTE_VALUES = 256
};

typedef struct fuzz_input {
    const uint8_t *bytes;
    size_t left;
} fuzz_input;

static const char *const fuzz_names[CHOICES] = {"a", "ab", "disk-1"};
static const char *const fuzz_subjects[CHOICES] = {"b", "disk 1", "disk 10"};

static char fuzz_room[ALARMLINE_LOOK_LONGEST + 1];
static alarmline fuzz_alarm;
static alarmline fuzz_zero;
static alarmline_look fuzz_look;
static alarmline_look fuzz_zero_look;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void read_one(core_str_t text) {
    core_buf_t into;
    memset(&fuzz_alarm, 0x5A, sizeof fuzz_alarm);
    if (!alarmline_read(text, &fuzz_alarm)) {
        require(memcmp(&fuzz_alarm, &fuzz_zero, sizeof fuzz_zero) == 0);
        return;
    }
    require(text.len <= ALARMLINE_LONGEST);
    require(core_buf_init(&into, fuzz_room, sizeof fuzz_room));
    require(alarmline_write(&into, &fuzz_alarm));
    require(core_str_eq(core_buf_str(&into), text));
}

static void refuse_look(core_str_t text) {
    memset(&fuzz_look, 0x5A, sizeof fuzz_look);
    require(!alarmline_read_look(text, &fuzz_look));
    require(memcmp(&fuzz_look, &fuzz_zero_look, sizeof fuzz_zero_look) == 0);
}

static void read_whole(core_str_t text) {
    core_buf_t into;
    if (!alarmline_read_look(text, &fuzz_look)) {
        refuse_look(text);
        return;
    }
    require(text.len <= ALARMLINE_LOOK_LONGEST);
    require(core_buf_init(&into, fuzz_room, sizeof fuzz_room));
    require(alarmline_write_head(&into, &fuzz_look));
    for (uint32_t index = 0; index < fuzz_look.count; index++) {
        require(alarmline_next(&fuzz_look.alarms, &fuzz_alarm));
        require(alarmline_write(&into, &fuzz_alarm));
    }
    require(!alarmline_next(&fuzz_look.alarms, &fuzz_alarm));
    require(core_str_eq(core_buf_str(&into), text));
}

static uint32_t take(fuzz_input *input, uint32_t choices) {
    uint32_t byte = 0;
    if (input->left == 0u) return 0;
    byte = input->bytes[0];
    input->bytes++;
    input->left--;
    return byte % choices;
}

static bool put_alarms(core_buf_t *into, fuzz_input *input, uint32_t lines) {
    bool used[CHOICES][CHOICES] = {{false}};
    bool twice = false;
    for (uint32_t index = 0; index < lines; index++) {
        uint32_t name = take(input, CHOICES);
        uint32_t subject = take(input, CHOICES);
        alarmline built = {.title = core_str_from_cstr("t"), .since_ms = index, .run = take(input, CHOICES)};
        built.kind = core_str_from_cstr(fuzz_names[name]);
        built.subject = core_str_from_cstr(fuzz_subjects[subject]);
        require(alarmline_write(into, &built));
        twice = twice || used[name][subject];
        used[name][subject] = true;
    }
    return twice;
}

static void build_look(fuzz_input input) {
    uint32_t lines = take(&input, BUILT_MOST + 1u);
    uint32_t more = take(&input, 2u);
    uint32_t cut = take(&input, BYTE_VALUES) * BYTE_VALUES;
    alarmline_look head = {.watcher = core_str_from_cstr("fuzz"), .count = lines + more};
    core_buf_t into;
    core_str_t text;
    bool twice = false;
    cut += take(&input, BYTE_VALUES);
    require(core_buf_init(&into, fuzz_room, sizeof fuzz_room));
    require(alarmline_write_head(&into, &head));
    twice = put_alarms(&into, &input, lines);
    text = core_buf_str(&into);
    require(alarmline_read_look(text, &fuzz_look) == (more == 0u && !twice));
    text.len = cut % text.len;
    refuse_look(text);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_input input = {data, size};
    if (take(&input, 2u) == 1u) {
        build_look(input);
        return 0;
    }
    core_str_t text = {(const char *)input.bytes, input.left};
    read_one(text);
    read_whole(text);
    return 0;
}
