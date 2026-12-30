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

static const char *load_answer(const root_words *given) {
    const root_world *world = root_world_real();
    const char *folder = word_after(given, "--dir");
    ports_kfs_t data;
    if (world == NULL) return "the program cannot reach its system";
    if (folder == NULL) return NULL;
    if (!world->open(world->context, ROOT_PLACE_DATA, folder, &data)) return "cannot open the data directory";
    return rootload_answer_load(&next_one, &data);
}

static int32_t first_refused(const rootload_next *next) {
    return next->files[next->running].may_pass ? ROOT_EXIT_AGAIN : ROOT_EXIT_FAILED;
}

static int32_t is_of_use(const rootload_next *next, int32_t code) {
    return code == ROOT_EXIT_FAILED && next->counted ? ROOT_EXIT_AGAIN : code;
}

int32_t rootload_main(const rootload_host *host, int32_t count, char **words) {
    const rootswap_port port = rootload_next_port(&next_one);
    const char *refusal;
    root_words given;
    close_memory(host->program);
    next_one = (rootload_next){.host = host};
    next_one.place = (rootload_place){.own_allowed = host->own_folder_allowed};
    next_one.place.folder = take_folder(&count, words);
    if (next_one.place.folder == NULL) return refuse(host->program, USAGE, ROOT_EXIT_USAGE);
    given = (root_words){.count = count, .words = words};
    refusal = load_answer(&given);
    if (refusal != NULL) return refuse(host->program, refusal, ROOT_EXIT_FAILED);
    refusal = rootload_first(&next_one);
    if (refusal != NULL) return refuse(host->program, refusal, first_refused(&next_one));
    rootload_tell_loaded(host->program, &next_one.files[next_one.running]);
    return is_of_use(&next_one, rootswap_main(&next_one.seats[next_one.running].config, &port, &given));
}
