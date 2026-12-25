#include <errno.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/drv/treeput/src/treeput_parts.h"

enum { TREEPUT_NUMBER_BYTES = 24 };

typedef struct treeput_listing {
    int32_t folder;
    char *names;
    size_t used;
    size_t length;
} treeput_listing;

static const char treeput_old[] = "old";

static int treeput_remove_any(const treeput *folder, const treeput_place *place) {
    const treeput_config *config = &folder->config;
    const int answer = config->sys->remove(config->sys_context, place, false);
    return answer == -EISDIR || answer == -EPERM ? config->sys->remove(config->sys_context, place, true) : answer;
}

static bool treeput_is_filled(int answer) {
    return answer == -ENOTEMPTY || answer == -EEXIST;
}

static treeput_rc treeput_open_listing(treeput *folder, const treeput_place *place, treeput_listing *listing) {
    const treeput_config *config = &folder->config;
    (void)config->sys->allow(config->sys_context, place);
    listing->folder = config->sys->open(config->sys_context, place);
    return treeput_code(listing->folder);
}

static treeput_rc treeput_close_listing(treeput *folder, const treeput_place *place, const treeput_listing *listing, treeput_rc result) {
    const treeput_config *config = &folder->config;
    config->sys->close(config->sys_context, listing->folder);
    return result == TREEPUT_OK ? treeput_code(config->sys->remove(config->sys_context, place, true)) : result;
}

static treeput_rc treeput_next_name(treeput *folder, treeput_listing *listing, treeput_place *place) {
    const treeput_config *config = &folder->config;
    *place = (treeput_place){listing->folder, NULL};
    if (listing->used >= listing->length) {
        const int64_t length = config->sys->list(config->sys_context, listing->folder, listing->names, TREEPUT_LISTING_BYTES);
        if (length <= 0) return treeput_code(length);
        listing->used = 0;
        listing->length = (size_t)length;
    }
    place->name = listing->names + listing->used;
    listing->used += strlen(place->name) + 1u;
    return TREEPUT_OK;
}

static treeput_rc treeput_lift(treeput *folder, const treeput_place *place, int outer) {
    const treeput_config *config = &folder->config;
    int answer;
    (void)config->sys->allow(config->sys_context, place);
    do {
        char number[TREEPUT_NUMBER_BYTES] = {0};
        const treeput_place target = {outer, number};
        core_buf_t text;
        if (!core_buf_init(&text, number, sizeof number - 1u)) return TREEPUT_FAILED;
        core_buf_put_u64(&text, folder->lifted);
        folder->lifted++;
        answer = config->sys->move(config->sys_context, place, &target);
    } while (treeput_is_filled(answer) || answer == -ENOTDIR);
    return treeput_code(answer);
}

static treeput_rc treeput_remove_or_lift(treeput *folder, const treeput_place *place, int outer) {
    const int answer = treeput_remove_any(folder, place);
    return treeput_is_filled(answer) ? treeput_lift(folder, place, outer) : treeput_code(answer);
}

static treeput_rc treeput_empty_inner(treeput *folder, const treeput_place *place) {
    treeput_listing listing = {.names = folder->names[1]};
    treeput_place inner = {place->above, place->name};
    treeput_rc result = treeput_open_listing(folder, place, &listing);
    if (result != TREEPUT_OK) return result;
    while (result == TREEPUT_OK && inner.name != NULL) {
        result = treeput_next_name(folder, &listing, &inner);
        if (result == TREEPUT_OK && inner.name != NULL) result = treeput_remove_or_lift(folder, &inner, place->above);
    }
    return treeput_close_listing(folder, place, &listing, result);
}

static treeput_rc treeput_remove_whole(treeput *folder, const treeput_place *place) {
    const int answer = treeput_remove_any(folder, place);
    return treeput_is_filled(answer) ? treeput_empty_inner(folder, place) : treeput_code(answer);
}

static treeput_rc treeput_empty_old(treeput *folder, const treeput_place *old) {
    treeput_listing listing = {.names = folder->names[0]};
    treeput_place inner = *old;
    treeput_rc result = treeput_open_listing(folder, old, &listing);
    if (result != TREEPUT_OK) return result;
    while (result == TREEPUT_OK && inner.name != NULL) {
        result = treeput_next_name(folder, &listing, &inner);
        if (result == TREEPUT_OK && inner.name != NULL) result = treeput_remove_whole(folder, &inner);
    }
    return treeput_close_listing(folder, old, &listing, result);
}

treeput_rc treeput_clear(treeput *folder) {
    const treeput_place old = treeput_outer(folder, treeput_old);
    const int answer = treeput_remove_any(folder, &old);
    if (answer == -ENOENT) return TREEPUT_OK;
    return treeput_is_filled(answer) ? treeput_empty_old(folder, &old) : treeput_code(answer);
}

treeput_rc treeput_put_away(treeput *folder, const treeput_place *place) {
    const treeput_config *config = &folder->config;
    const treeput_place old = treeput_outer(folder, treeput_old);
    int answer = treeput_remove_any(folder, place);
    treeput_rc result;
    if (answer == -ENOENT) return TREEPUT_OK;
    if (!treeput_is_filled(answer)) return treeput_code(answer);
    result = treeput_clear(folder);
    if (result != TREEPUT_OK) return result;
    (void)config->sys->allow(config->sys_context, place);
    answer = config->sys->move(config->sys_context, place, &old);
    return answer < 0 ? treeput_code(answer) : treeput_clear(folder);
}
