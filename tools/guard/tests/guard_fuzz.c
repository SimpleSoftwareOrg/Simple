#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/guard/guard.h"

enum { FILES = 6, CHOICES = 8, SIDES = 2, FILE_BYTES_USED = FILES * SIDES };

typedef struct fuzz_side {
    const uint8_t *choices;
    bool old;
} fuzz_side;

static const char list_text[] = "shut\tlines_shut\nopen\tlines_open\nbox\tsealed\ngate\tjudge\n";
static const char *const names[FILES] = {"shut", "open", "box/one", "gate", "free", "tools/guard/files.tsv"};
static const char *const texts[CHOICES] = {"a\n", "a\nb\n", "b\n", "", "a", "a 1\n", "a 2\n", "shut\tlines_open\n"};

static guard_work g_work;
static guardfiles_space g_space;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t number_of(core_str_t path) {
    uint32_t number = 0;
    while (number < FILES && !core_str_eq(path, core_str_from_cstr(names[number]))) number++;
    return number;
}

static uint32_t choice_of(const fuzz_side *side, uint32_t number) {
    return side->choices[2 * number + (side->old ? 0U : 1U)] % (CHOICES + 2U);
}

static const char *text_of(const fuzz_side *side, uint32_t number) {
    const uint32_t choice = choice_of(side, number);
    if (number == FILES - 1U && side->old && choice < CHOICES) return list_text;
    return choice < CHOICES ? texts[choice] : NULL;
}

static guard_state read_side(void *context, core_str_t path, guard_file *file) {
    const fuzz_side *side = context;
    const uint32_t number = number_of(path);
    const char *text = number == FILES ? NULL : text_of(side, number);
    if (number != FILES && choice_of(side, number) == CHOICES) return GUARD_NOT_PLAIN;
    if (text == NULL) return GUARD_MISSING;
    file->size = strlen(text);
    memcpy(file->bytes, text, file->size);
    return GUARD_PLAIN;
}

static guardfiles_file shown(const fuzz_side *side, uint32_t number) {
    const char *text = text_of(side, number);
    if (choice_of(side, number) == CHOICES) return (guardfiles_file){"", 1, true};
    if (text == NULL) return (guardfiles_file){.there = false};
    return (guardfiles_file){text, strlen(text) & UINT32_MAX, true};
}

static bool all_known(core_str_t paths, const fuzz_side *before, const fuzz_side *after, uint32_t *wanted) {
    core_str_t path;
    if (paths.len == 0 || paths.ptr[paths.len - 1] != '\n') return false;
    while (core_str_split_once(paths, (core_str_t){"\n", 1}, &path, &paths)) {
        const uint32_t number = number_of(path);
        if (number == FILES || (!shown(before, number).there && !shown(after, number).there)) return false;
        *wanted |= 1U << number;
    }
    return true;
}

static int32_t exit_at_once(const fuzz_side *before, const fuzz_side *after, uint32_t wanted) {
    static const int32_t exits[] = {GUARD_NOBODY, GUARD_TWO_READERS, GUARD_OWNER, GUARD_JUDGE_ALONE};
    static guardfiles_change changes[FILES];
    static guardfiles_answer answers[FILES];
    guardfiles_input input = {.list_path = core_str_from_cstr(guard_list_path), .list = shown(before, FILES - 1U), .changes = changes};
    for (uint32_t number = 0; number < FILES; number++) {
        if ((wanted & (1U << number)) == 0) continue;
        changes[input.change_count++] =
            (guardfiles_change){core_str_from_cstr(names[number]), shown(before, number), shown(after, number)};
    }
    return exits[guardfiles_asks(guardfiles_judge(&g_space, &input, answers))];
}

static size_t write_paths(char *paths, const uint8_t *data, size_t size) {
    size_t used = 0;
    for (size_t index = 0; index < size && index < 64; index++) {
        const char *name = data[index] % 16 < FILES ? names[data[index] % 16] : "";
        const size_t length = strlen(name);
        memcpy(paths + used, name, length);
        used += length;
        paths[used++] = data[index] % 16 == 15 ? 'x' : '\n';
    }
    return used;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static char paths[4096];
    if (size < FILE_BYTES_USED) return 0;
    fuzz_side before = {data, true};
    fuzz_side after = {data, false};
    guard_change change = {.before = {&before, read_side}, .after = {&after, read_side}};
    uint32_t wanted = 0;
    guard_result result;
    change.paths = (core_str_t){paths, write_paths(paths, data + FILE_BYTES_USED, size - FILE_BYTES_USED)};
    result = guard_look(&g_work, &change);
    if (all_known(change.paths, &before, &after, &wanted)) require(result.exit == exit_at_once(&before, &after, wanted));
    else require(result.exit == GUARD_NO_ANSWER && result.fault != GUARD_NO_FAULT);
    return 0;
}
