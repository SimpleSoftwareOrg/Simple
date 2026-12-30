#include <stddef.h>
#include <string.h>

#include "apps/factory/loop/issue/src/loopissue_parts.h"
#include "apps/factory/loop/read/looptext.h"

static bool loopissue_text_names(core_str_t text, core_str_t file) {
    core_str_t other;
    while (loopissue_next_file(&text, &other)) {
        if (core_str_eq(other, file)) return true;
    }
    return false;
}

static bool loopissue_pair_has(core_str_t pair, core_str_t file) {
    static const char between[] = " b/";
    const size_t length = strlen(between);
    size_t end;
    if (pair.len < file.len + length) return false;
    end = pair.len - file.len;
    if (core_str_eq(looptext_head(pair, file.len), file) && looptext_begins(looptext_rest(pair, file.len), between)) return true;
    return end >= length && core_str_eq(looptext_rest(pair, end), file) && looptext_begins(looptext_rest(pair, end - length), between);
}

static bool loopissue_patch_touches(core_str_t patch, core_str_t file) {
    core_str_t line;
    while (looptext_line(&patch, &line)) {
        if (looptext_take(&line, "diff --git a/") && loopissue_pair_has(line, file)) return true;
    }
    return false;
}

static core_str_t loopissue_shared_file(core_str_t body, const loopissue_neighbour *neighbour) {
    core_str_t best = {NULL, 0};
    core_str_t file;
    while (loopissue_next_file(&body, &file)) {
        const bool same = neighbour->has_patch ? loopissue_patch_touches(neighbour->text, file) : loopissue_text_names(neighbour->text, file);
        if (same && (best.len == 0 || loopissue_smaller(file, best))) best = file;
    }
    return best;
}

const loopissue_neighbour *loopissue_waits_for_neighbour(const loopissue *issue, const loopissue_neighbours *neighbours, core_buf_t *why) {
    for (uint32_t index = 0; index < neighbours->count; index++) {
        const loopissue_neighbour *neighbour = &neighbours->one[index];
        core_str_t file;
        if (neighbour->issue == issue->number) continue;
        file = loopissue_shared_file(issue->body, neighbour);
        if (file.len == 0) continue;
        looptext_put(why, neighbour->has_patch ? "the patch of #" : "the run of #");
        core_buf_put_u64(why, (uint64_t)neighbour->issue);
        looptext_put(why, " has to do with ");
        core_buf_put_str(why, file);
        return neighbour;
    }
    return NULL;
}
