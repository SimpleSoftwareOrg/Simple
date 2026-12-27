#include <stdlib.h>

#include "apps/factory/loop/issue/loopconf.h"
#include "apps/factory/loop/issue/loopgithub.h"
#include "apps/factory/loop/issue/loopissue.h"

enum { LOOPISSUE_FUZZ_ARENA = 4194304, LOOPISSUE_FUZZ_WHY = 512 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static loopissue_needs loopissue_fuzz_needs;
static loopissue_pulls loopissue_fuzz_pulls;
static loopissue loopissue_fuzz_issue;
static loopgithub_pull loopissue_fuzz_pull;
static loopconf loopissue_fuzz_conf;
static loopconf_order loopissue_fuzz_order;
static loopconf_words loopissue_fuzz_judges;
static char loopissue_fuzz_words[LOOPISSUE_FUZZ_WHY];
static _Alignas(64) unsigned char loopissue_fuzz_memory[LOOPISSUE_FUZZ_ARENA];

static core_arena_t *loopissue_fuzz_arena(void) {
    static core_arena_t arena;
    (void)core_arena_init(&arena, loopissue_fuzz_memory, sizeof loopissue_fuzz_memory);
    return &arena;
}

static void loopissue_fuzz_answers(core_str_t text) {
    core_str_t word;
    if (loopgithub_read_pull(loopissue_fuzz_arena(), text, core_str_from_cstr("ci green"), &loopissue_fuzz_pull)
        && loopissue_fuzz_pull.green && loopissue_fuzz_pull.red) abort();
    if (loopgithub_read_pulls(loopissue_fuzz_arena(), text, &loopissue_fuzz_pulls) && loopissue_fuzz_pulls.count > LOOPISSUE_PULLS) abort();
    (void)loopgithub_read_issue(loopissue_fuzz_arena(), text, &loopissue_fuzz_issue);
    (void)loopissue_is_decision(text);
    (void)loopgithub_read_state(loopissue_fuzz_arena(), text, &word);
    (void)loopgithub_read_deploy(loopissue_fuzz_arena(), text, &word);
    (void)loopconf_read(loopissue_fuzz_arena(), text, &loopissue_fuzz_conf);
    (void)loopconf_read_order(loopissue_fuzz_arena(), text, &loopissue_fuzz_order);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const core_str_t text = {(const char *)data, size};
    const core_str_t path = core_str_from_cstr("lib/a.c");
    core_buf_t why;
    loopissue_read_needs(text, core_str_from_cstr("o/r"), &loopissue_fuzz_needs);
    if (loopissue_fuzz_needs.count > LOOPISSUE_NEEDS) abort();
    loopissue_fuzz_judges.word[0] = core_str_from_cstr("gate");
    loopissue_fuzz_judges.word[1] = core_str_from_cstr("a.json");
    loopissue_fuzz_judges.count = 2;
    (void)loopissue_names_judge(text, &loopissue_fuzz_judges);
    (void)loopissue_has_done_list(text);
    loopissue_fuzz_answers(text);
    (void)core_buf_init(&why, loopissue_fuzz_words, sizeof loopissue_fuzz_words);
    loopissue_fuzz_issue = (loopissue){.number = 7, .body = text};
    loopissue_fuzz_pulls.count = 1;
    loopissue_fuzz_pulls.pull[0] = (loopissue_pull){.number = 3, .body = text, .file = &path, .files = 1};
    (void)loopissue_waits_for_pull(&loopissue_fuzz_issue, &loopissue_fuzz_pulls, &why);
    return 0;
}
