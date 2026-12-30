#include <stddef.h>
#include <string.h>

#include "apps/factory/loop/clean/loopclean.h"
#include "apps/factory/loop/read/looptext.h"
#include "lib/fmt/jdom/jdom.h"
#include "rt/require.h"

enum { LOOPCLEAN_SECONDS = 30, LOOPCLEAN_AT_ONCE = 32 };

bool loopclean_below(core_str_t place, core_str_t folder) {
    if (folder.len > 0 && folder.ptr[folder.len - 1u] == '/') folder.len--;
    if (place.len <= folder.len || place.ptr[folder.len] != '/') return false;
    return core_str_eq(looptext_head(place, folder.len), folder);
}

bool loopclean_sees(core_str_t place, core_str_t top, core_str_t folder) {
    if (!loopclean_below(place, top)) return false;
    return core_str_eq(place, folder) || loopclean_below(place, folder) || loopclean_below(folder, place);
}

static bool loopclean_call(loopclean *clean) {
    return loopcommand_run(clean->world, &clean->command, &clean->answer) && clean->answer.code == 0;
}

static const json_value_t *loopclean_get(const json_value_t *root, const char *name) {
    return json_obj_get(root, core_str_from_cstr(name));
}

static bool loopclean_free_of(loopclean *clean, const json_value_t *mount) {
    core_str_t source = {NULL, 0};
    core_buf_t place;
    CORE_BUF_START(&place, clean->place);
    if (json_type(mount) != JSON_OBJECT) return false;
    if (!json_get_str(loopclean_get(mount, "Source"), &source) || source.len == 0) return true;
    if (!clean->world->ops->real(clean->world->context, source, &place) || core_buf_overflow(&place)) return false;
    return !loopclean_sees(core_buf_str(&place), core_str_from_cstr(clean->top), core_str_from_cstr(clean->folder));
}

static bool loopclean_box_free(loopclean *clean, const json_value_t *box) {
    const json_value_t *mounts = loopclean_get(box, "Mounts");
    if (json_type(mounts) != JSON_ARRAY) return false;
    for (size_t index = 0; index < json_len(mounts); index++) {
        if (!loopclean_free_of(clean, json_at(mounts, index))) return false;
    }
    return true;
}

static bool loopclean_boxes_free(loopclean *clean, uint32_t asked) {
    const json_value_t *root = NULL;
    rigor_require(core_arena_reset_to(clean->arena, 0));
    if (json_parse(clean->arena, clean->answer.out, NULL, &root, NULL) != JSON_OK || json_type(root) != JSON_ARRAY) return false;
    if (json_len(root) != asked) return false;
    for (size_t index = 0; index < json_len(root); index++) {
        if (!loopclean_box_free(clean, json_at(root, index))) return false;
    }
    return true;
}

static bool loopclean_is_name(core_str_t name) {
    for (size_t index = 0; index < name.len; index++) {
        if (!looptext_letter(name.ptr[index])) return false;
    }
    return name.len > 0;
}

static bool loopclean_ask_some(loopclean *clean, const loopclean_asked *asked, core_str_t *names) {
    core_str_t name;
    uint32_t count = 0;
    loopcommand_begin(&clean->command, asked->docker, LOOPCLEAN_SECONDS);
    loopcommand_add_words(&clean->command, "inspect");
    while (count < LOOPCLEAN_AT_ONCE && looptext_line(names, &name)) {
        if (!loopclean_is_name(name)) return false;
        loopcommand_add(&clean->command, name);
        count++;
    }
    return count == 0 || (loopclean_call(clean) && loopclean_boxes_free(clean, count));
}

bool loopclean_mounted(loopclean *clean, const loopclean_asked *asked) {
    core_str_t names;
    loopcommand_begin(&clean->command, asked->docker, LOOPCLEAN_SECONDS);
    loopcommand_add_words(&clean->command, "ps -q");
    if (!loopclean_call(clean) || !looptext_copy(clean->names, sizeof clean->names, core_str_trim(clean->answer.out))) return true;
    names = core_str_from_cstr(clean->names);
    while (names.len > 0) {
        if (!loopclean_ask_some(clean, asked, &names)) return true;
    }
    return false;
}
