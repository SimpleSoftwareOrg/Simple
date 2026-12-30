#include <stddef.h>

#include "lib/drv/rootload/src/rootload_internal.h"
#include "lib/drv/rootsetup/rootsetup.h"

enum { FLAG_WORDS = 2 };

static rootload_next next_one;

static int32_t refuse(const char *program, const char *sentence, int32_t code) {
    rootload_tell_refusal(program, (core_str_t){NULL, 0}, sentence);
    return code;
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

static bool seat_first(void) {
    rootapp_state state = rootload_seat(&next_one, 0);
    while (state == ROOTAPP_GOING) state = rootapp_turn(&next_one.seats[0]);
    return state == ROOTAPP_READY;
}

int32_t rootload_main(const rootload_host *host, int32_t count, char **words) {
    rootload_place place = {.own_allowed = host->own_folder_allowed};
    const rootswap_port port = rootload_next_port(&next_one);
    root_words given;
    next_one = (rootload_next){.host = host};
    place.folder = take_folder(&count, words);
    if (place.folder == NULL) return refuse(host->program, "--app-dir FOLDER is missing", ROOT_EXIT_USAGE);
    if (!rootload_ordered(&next_one.files[0], &place)) return refuse(host->program, next_one.files[0].sentence, ROOT_EXIT_FAILED);
    if (!seat_first()) return refuse(host->program, next_one.seats[0].sentence, ROOT_EXIT_FAILED);
    place.after = next_one.files[0].order.number;
    next_one.place = place;
    rootload_tell_loaded(host->program, &next_one.files[0]);
    given = (root_words){.count = count, .words = words};
    return rootswap_main(&next_one.seats[0].config, &port, &given);
}
