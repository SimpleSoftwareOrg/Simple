#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/lake/straywork/straykeep.h"
#include "tools/lake/straywork/straylist.h"
#include "tools/lake/straywork/straylook.h"
#include "tools/lake/straywork/straystat.h"
#include "tools/lake/straywork/tests/straykit.h"

enum { FUZZ_LOOKS = 200, FUZZ_WORD = 3, FUZZ_PROCESSES = 7, FUZZ_FIRST = 2, FUZZ_TOGETHER = 128 };

static straylist fuzz_list;
static straylook fuzz_look;
static uint64_t fuzz_begun;
static uint64_t fuzz_ended;
static uint32_t fuzz_steady;
static char fuzz_text[STRAYDAY_LINE_MAX];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void stray_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void stray_fuzz_names(core_str_t text) {
    if (!straylist_read(&fuzz_list, text, core_str_from_cstr("/a"))) {
        return;
    }
    for (uint32_t index = 0; index < fuzz_list.names; index++) {
        core_str_t name = fuzz_list.name[index];
        name.len = name.len < STRAYLIST_KERNEL_BYTES ? name.len : STRAYLIST_KERNEL_BYTES;
        stray_fuzz_require(straylist_find(&fuzz_list, name) <= index);
    }
}

static void stray_fuzz_day(core_str_t text) {
    core_buf_t into;
    strayday day;
    int32_t date = 0;
    (void)core_buf_init(&into, fuzz_text, sizeof fuzz_text);
    if (strayday_read(text, &day)) {
        stray_fuzz_require(strayday_write(&into, &day) && core_str_eq(text, core_buf_str(&into)));
    }
    for (straykeep_kind kind = STRAYKEEP_STRAYS; kind < STRAYKEEP_KINDS; kind++) {
        (void)core_buf_init(&into, fuzz_text, sizeof fuzz_text);
        if (straykeep_take_name(text, kind, &date)) {
            stray_fuzz_require(straykeep_put_name(&into, kind, date) && core_str_eq(text, core_buf_str(&into)));
        }
    }
}

static void stray_fuzz_texts(core_str_t text) {
    straystat stat;
    uint64_t number = 0;
    if (straystat_read(text, &stat)) {
        stray_fuzz_require(stat.ticks <= 2u * STRAYSTAT_TICKS_MOST && stat.name.len < text.len);
    }
    (void)straystat_peak(text, &number);
    if (straystat_busy(text, &number)) {
        stray_fuzz_require(number <= 6u * STRAYSTAT_TICKS_MOST);
    }
    stray_fuzz_names(text);
    stray_fuzz_day(text);
}

static void stray_fuzz_ended(void *ctx, const straylook_row *row) {
    (void)ctx;
    stray_fuzz_require(row->process >= FUZZ_FIRST && row->first_ms <= row->last_ms);
    fuzz_ended++;
}

static void stray_fuzz_begin(void) {
    straykit_clear();
    memset(&fuzz_look, 0, sizeof fuzz_look);
    (void)straylist_read(&fuzz_list, core_str_from_cstr("cc1,ld"), core_str_from_cstr("/work/box"));
    fuzz_look.list = &fuzz_list;
    fuzz_look.processes = straykit_processes;
    fuzz_look.ended = stray_fuzz_ended;
    fuzz_look.reader.ops = &straykit_reading;
    fuzz_begun = 0;
    fuzz_ended = 0;
    fuzz_steady = 0;
}

static void stray_fuzz_change(const uint8_t *word) {
    static const char *const names[] = {"cc1", "ld", "bash"};
    uint32_t process = FUZZ_FIRST + word[0] / 2u % FUZZ_PROCESSES;
    straykit_process *found;
    if (word[0] % 2u == 0u && word[0] < FUZZ_TOGETHER) {
        return;
    }
    fuzz_steady = 0;
    if (word[1] % 4u == 0u) {
        straykit_drop(process);
        return;
    }
    found = straykit_put(process, names[word[1] / 4u % 3u], word[1] / 16u % 2u == 0u ? "/u" : "/work/box/a");
    found->state = word[1] / 32u % 4u == 0u ? 'Z' : 'R';
    found->start = word[2] % 3u;
    found->ticks = word[2];
}

static bool stray_fuzz_is_stray(const straykit_process *found) {
    return found != NULL && strcmp(found->name, "bash") != 0 && strcmp(found->group, "/u") == 0 && found->state != 'Z';
}

static void stray_fuzz_check(void) {
    uint32_t strays = 0;
    for (uint32_t index = 0; index < fuzz_look.running; index++) {
        const straylook_row *row = &fuzz_look.row[index];
        const straykit_process *found = straykit_find(row->process);
        stray_fuzz_require(stray_fuzz_is_stray(found) && row->start == found->start && row->ticks == found->ticks);
        stray_fuzz_require(core_str_eq(fuzz_list.name[row->name], core_str_from_cstr(found->name)));
    }
    for (uint32_t process = FUZZ_FIRST; process < FUZZ_FIRST + FUZZ_PROCESSES; process++) {
        strays += stray_fuzz_is_stray(straykit_find(process)) ? 1u : 0u;
    }
    stray_fuzz_require(fuzz_look.running <= strays && (fuzz_steady < STRAYLOOK_TURNS || fuzz_look.running == strays));
    stray_fuzz_require(fuzz_begun == fuzz_ended + fuzz_look.running);
}

static void stray_fuzz_world(const uint8_t *data, size_t size) {
    straylook_result result;
    stray_fuzz_begin();
    for (size_t turn = 0; turn < FUZZ_LOOKS && (turn + 1u) * FUZZ_WORD <= size; turn++) {
        fuzz_steady++;
        stray_fuzz_change(data + turn * FUZZ_WORD);
        if (data[turn * FUZZ_WORD] >= FUZZ_TOGETHER) {
            continue;
        }
        stray_fuzz_require(straylook_take(&fuzz_look, (int64_t)turn, &result) && result.running == fuzz_look.running);
        fuzz_begun += result.begun;
        stray_fuzz_check();
    }
    straylook_end(&fuzz_look);
    stray_fuzz_require(fuzz_begun == fuzz_ended);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size > 0u && data[0] % 2u == 0u) {
        stray_fuzz_texts((core_str_t){(const char *)data + 1, size - 1u});
    } else if (size > 0u) {
        stray_fuzz_world(data + 1, size - 1u);
    }
    return 0;
}
