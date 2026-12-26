#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/landing/catalog/tests/landing_fold.h"
#include "lib/mod/landing/catalog/tests/landing_kit_text.h"

static void put_word(core_buf_t *into, const char *text) {
    core_buf_put_str(into, core_str_from_cstr(text));
}

static void put_number(core_buf_t *into, uint64_t number) {
    core_buf_put_char(into, ' ');
    core_buf_put_u64(into, number);
}

static void put_id(core_buf_t *into, const uint8_t *name, uint32_t id_bytes) {
    core_buf_put_char(into, ' ');
    landing_kit_hex(into, name, id_bytes <= LANDING_DIGEST_BYTES ? id_bytes : LANDING_DIGEST_BYTES);
}

static void put_key(core_buf_t *into, const landing_key *key) {
    put_number(into, key->seq);
    core_buf_put_char(into, '.');
    core_buf_put_u64(into, key->cluster);
    core_buf_put_char(into, '.');
    core_buf_put_u64(into, key->epoch);
}

static void put_head(core_buf_t *into, const landing_opened *said) {
    put_word(into, "order");
    put_number(into, said->attempt);
    put_word(into, said->line == LANDING_LINE_LATEST ? " latest" : " good");
    put_number(into, said->landing);
    put_word(into, "\nfrom");
    put_id(into, said->from_commit, said->id_bytes);
    put_id(into, said->from_tree, said->id_bytes);
    put_word(into, "\nto");
    put_id(into, said->to_commit, said->id_bytes);
    put_id(into, said->to_tree, said->id_bytes);
}

static bool put_question(core_buf_t *into, const landing_opened *said, const landing_fold_build *build) {
    uint8_t digest[LANDING_DIGEST_BYTES];
    core_str_t text = {build->question, build->asked.question_bytes};
    if (!sha256_of(text.ptr, text.len, digest) || memcmp(digest, said->question, sizeof digest) != 0) return false;
    if (memcmp(build->told.answer, said->answer, sizeof digest) != 0) return false;
    put_word(into, "\nquestion");
    put_number(into, text.len);
    put_id(into, digest, sizeof digest);
    core_buf_put_char(into, '\n');
    core_buf_put_str(into, text);
    put_word(into, "build");
    put_number(into, said->build);
    put_id(into, build->asked.key, LANDING_DIGEST_BYTES);
    put_word(into, "\nanswer");
    put_id(into, build->told.answer, LANDING_DIGEST_BYTES);
    core_buf_put_char(into, '\n');
    return true;
}

static bool put_cleared(core_buf_t *into, const landing_fold *fold, uint32_t build, uint32_t check) {
    const landing_cleared *cleared = landing_fold_cleared(fold, build, check);
    const landing_fold_check *named = &fold->checks[check % LANDING_FOLD_CHECKS];
    if (cleared == NULL || named->known == 0) return false;
    put_word(into, "cleared ");
    core_buf_put_str(into, (core_str_t){named->name, named->name_bytes});
    put_number(into, cleared->why);
    if (cleared->why == LANDING_CLEARED_AGREED) {
        put_number(into, cleared->change);
        core_buf_put_char(into, '.');
        core_buf_put_u64(into, cleared->version);
    } else {
        put_number(into, cleared->why == LANDING_CLEARED_UNSTEADY ? cleared->green_build : cleared->landing);
    }
    core_buf_put_char(into, '\n');
    return true;
}

static void put_folders(core_buf_t *into, const landing_fold_yes *yes) {
    for (uint32_t index = 0; index < yes->said.folders_bytes; index++) {
        if (index == 0) core_buf_put_char(into, ' ');
        if (yes->folders[index] != 0) core_buf_put_char(into, yes->folders[index]);
        if (yes->folders[index] == 0 && index + 1 < yes->said.folders_bytes) core_buf_put_char(into, ' ');
    }
}

static uint32_t put_yeses(core_buf_t *into, const landing_fold *fold, const landing_opened_row *row) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < fold->yes_count; index++) {
        const landing_fold_yes *yes = &fold->yeses[index];
        if (yes->taken == 0 || yes->said.change != row->change || yes->said.version != row->version) continue;
        put_word(into, "yes");
        put_number(into, yes->said.kind);
        put_number(into, yes->said.role);
        put_key(into, &yes->said.run);
        put_number(into, yes->said.person);
        put_key(into, &yes->said.settled);
        put_folders(into, yes);
        core_buf_put_char(into, '\n');
        count++;
    }
    return count;
}

static bool put_change(core_buf_t *into, const landing_fold *fold, const landing_opened_row *row, uint32_t id_bytes) {
    put_word(into, "change");
    put_number(into, row->change);
    core_buf_put_char(into, '.');
    core_buf_put_u64(into, row->version);
    put_key(into, &row->item);
    put_id(into, row->commit, id_bytes);
    put_number(into, row->takes_back);
    core_buf_put_char(into, '\n');
    return put_yeses(into, fold, row) != 0;
}

bool landing_fold_order(const landing_fold *fold, uint32_t line, core_buf_t *into) {
    const landing_fold_open *open = &fold->open[line - 1];
    const landing_fold_build *build = &fold->builds[open->said.build % LANDING_FOLD_BUILDS];
    if (open->said.attempt == 0 || open->said.changes > LANDING_STACK_MOST) return false;
    put_head(into, &open->said);
    if (!put_question(into, &open->said, build)) return false;
    for (uint32_t index = 0; index < build->told.named; index++) {
        if (!put_cleared(into, fold, open->said.build, build->reds[index].check)) return false;
    }
    for (uint32_t index = 0; index < open->said.changes; index++) {
        if (!put_change(into, fold, &open->rows[index], open->said.id_bytes)) return false;
    }
    return !core_buf_overflow(into);
}
