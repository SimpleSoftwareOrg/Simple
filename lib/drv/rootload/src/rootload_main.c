#include <stddef.h>
#include <sys/prctl.h>

#include "lib/drv/rootload/src/rootload_internal.h"
#include "lib/drv/rootsetup/rootsetup.h"
#include "lib/io/posix_own/posix_own.h"

enum { FLAG_WORDS = 2 };

static const char USAGE[] = "--app-dir FOLDER is missing, usage: serve --app-dir FOLDER --dir D --port P";

static rootload_next next_one;

static void complain(const char *program, const char *sentence) {
    rootload_tell_refusal(program, (core_str_t){NULL, 0}, sentence);
}

static int32_t refuse(const char *program, const char *sentence, int32_t code) {
    complain(program, sentence);
    return code;
}

static bool memory_closed(void) {
    return prctl(PR_SET_DUMPABLE, 0UL, 0UL, 0UL, 0UL) == 0;
}

static void close_memory(const char *program) {
    if (!pown_open()) complain(program, "the program cannot look at its own memory, an application that was exchanged will stay loaded");
    if (!memory_closed()) complain(program, "the system can still write this server's memory to a core file");
}

static const char *take_folder(int32_t *count, char **words) {
    for (int32_t index = 1; index + 1 < *count; index++) {
        const char *folder = words[index + 1];
        if (!core_str_eq(core_str_from_cstr(words[index]), core_str_from_cstr("--app-dir"))) continue;
        for (int32_t next = index + FLAG_WORDS; next < *count; next++) words[next - FLAG_WORDS] = words[next];
        *count -= FLAG_WORDS;
        return folder;
    }
    return NULL;
}

static const char *word_after(const root_words *given, const char *flag) {
    for (int32_t index = 1; index + 1 < given->count; index++) {
        if (core_str_eq(core_str_from_cstr(given->words[index]), core_str_from_cstr(flag))) return given->words[index + 1];
    }
    return NULL;
}

static const char *load_answer(const root_world *world, const root_words *given) {
    const char *folder = word_after(given, "--dir");
    ports_kfs_t data;
    if (world == NULL) return "the program cannot reach its system";
    if (folder == NULL) return NULL;
    next_one.may_pass = !world->open(world->context, ROOT_PLACE_DATA, folder, &data);
    if (next_one.may_pass) return "cannot open the data directory";
    return rootload_answer_load(&next_one, &data);
}

static int32_t not_begun(const rootload_next *next, const char *sentence) {
    return refuse(next->host->program, sentence, next->may_pass ? ROOT_EXIT_AGAIN : ROOT_EXIT_FAILED);
}

static int32_t serve(const root_world *world, const root_words *given) {
    const rootswap_port port = rootload_next_port(&next_one);
    const char *refusal = load_answer(world, given);
    if (refusal == NULL) refusal = rootload_first(&next_one);
    if (refusal != NULL) return not_begun(&next_one, refusal);
    next_one.may_pass = false;
    rootload_tell_loaded(next_one.host->program, &next_one.files[next_one.running]);
    return rootswap_main(&next_one.seats[next_one.running].config, &port, given);
}

static uint64_t rest_until(const root_world *world, uint32_t rest_ms) {
    return world == NULL ? 0 : world->mono.ops->now_ms(world->mono.ctx) + rest_ms;
}

static bool is_from_outside(int32_t code) {
    return (next_one.is_stopped || next_one.may_pass) && (code == ROOT_EXIT_HOST || code == ROOT_EXIT_AGAIN);
}

static bool note_early_end(const root_world *world, const ports_kfs_t *data) {
    ports_wall_time_t now;
    if (world->wall.ops->now_utc(world->wall.ctx, &now) != PORTS_WALL_OK || now.sec <= 0) return false;
    return rootload_may_end_early(data, (uint64_t)now.sec);
}

static bool is_clear(const root_world *world, const root_words *words) {
    ports_kfs_t data;
    bool is_noted;
    if (!rootswap_clear_begins(world, words, &data)) return false;
    is_noted = note_early_end(world, &data);
    return rootswap_clear_ends(world) && is_noted;
}

static bool rests_until_clear(const root_world *world, const root_words *words, uint64_t until_ms) {
    const rootload_rest rest = {.world = world, .sleep = rootload_sleep, .until_ms = until_ms};
    while (rootload_rest_looks(&rest)) {
        if (is_clear(world, words)) return true;
    }
    return false;
}

static int32_t serve_and_rest(const root_words *given) {
    const root_world *world = root_world_real();
    const uint64_t until_ms = rest_until(world, next_one.host->rest_ms);
    const root_words words = *given;
    const int32_t code = serve(world, given);
    if (world == NULL || !is_from_outside(code)) return code;
    return rests_until_clear(world, &words, until_ms) ? ROOT_EXIT_AGAIN : code;
}

int32_t rootload_main(const rootload_host *host, int32_t count, char **words) {
    root_words given;
    close_memory(host->program);
    next_one = (rootload_next){.host = host};
    next_one.place = (rootload_place){.own_allowed = host->own_folder_allowed};
    next_one.place.folder = take_folder(&count, words);
    if (next_one.place.folder == NULL) return refuse(host->program, USAGE, ROOT_EXIT_USAGE);
    given = (root_words){.count = count, .words = words};
    return serve_and_rest(&given);
}
