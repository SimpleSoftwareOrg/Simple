#include "lib/fmt/landask/src/landask_internal.h"

#include <string.h>

#include "lib/fmt/sha256/sha256.h"

_Static_assert((int)BUILDASK_DIGEST_BYTES == (int)LANDQUESTION_DIGEST_BYTES, "both forms have 32-byte digests");

static void copy(buildask_digest *into, const landquestion_digest *from) {
    memcpy(into->bytes, from->bytes, sizeof into->bytes);
}

static bool tree_of(const landask_table *table, core_str_t name, buildask_digest *into) {
    for (size_t row = 0; row < table->tree_count; row++) {
        if (!core_str_eq(table->trees[row].name, name)) {
            continue;
        }
        *into = table->trees[row].tree;
        return landask_is_set(into);
    }
    return false;
}

static bool tools_known(const landask_table *table, const buildask_question *question) {
    for (size_t row = 0; row < table->tool_count; row++) {
        const landask_tools *pair = &table->tools[row];
        if (landask_same(pair->image.bytes, question->image.bytes) && landask_same(pair->engine.bytes, question->engine.bytes)) {
            return true;
        }
    }
    return false;
}

static landask_refusal fill_common(const landask_case *given, const landask_table *table, buildask_question *out) {
    const landquestion *question = given->question;
    *out = (buildask_question){.project = given->project, .part = 1, .parts = 1, .modes = given->modes, .store = given->store};
    out->wall_limit_ms = given->wall_limit_ms;
    out->memory_limit_bytes = given->memory_limit_bytes;
    copy(&out->policy, &question->rules_ahead);
    copy(&out->image, &question->image_ahead);
    copy(&out->engine, &question->program_ahead);
    copy(&out->asker, &question->digest);
    if (!tree_of(table, question->tree, &out->tree)) {
        return LANDASK_UNKNOWN_TREE;
    }
    if (!tree_of(table, question->tree_ahead, &out->against)) {
        return LANDASK_UNKNOWN_TREE_AHEAD;
    }
    return tools_known(table, out) ? LANDASK_FINE : LANDASK_UNKNOWN_TOOLS;
}

static landask_refusal fill_one(const landask_case *given, buildask_question *out) {
    if (!sha256_of(given->target.ptr, given->target.len, out->required.bytes)) {
        return LANDASK_NOT_WRITTEN;
    }
    if (given->question->target_count != 1u || !landask_same(out->required.bytes, given->question->targets.bytes)) {
        return LANDASK_OTHER_TARGET;
    }
    out->targets = given->target;
    out->kind = BUILDASK_FOLDER;
    out->use = BUILDASK_LOOK;
    return LANDASK_FINE;
}

static landask_refusal fill_line(const landquestion *question, buildask_question *out) {
    copy(&out->required, &question->targets);
    out->kind = question->use == LANDQUESTION_GOOD ? BUILDASK_WHOLE : BUILDASK_PARENTS;
    out->use = BUILDASK_LAND;
    return LANDASK_FINE;
}

static landask_refusal refuse_question(buildask_question *out, landask_refusal refusal) {
    memset(out, 0, sizeof *out);
    return refusal;
}

landask_refusal landask_question(core_buf_t *into, const landask_case *given, const landask_table *table, buildask_question *out) {
    landask_refusal refusal;
    memset(out, 0, sizeof *out);
    refusal = fill_common(given, table, out);
    if (refusal != LANDASK_FINE) {
        return refuse_question(out, refusal);
    }
    if (given->question->target_count == 0u) {
        return refuse_question(out, LANDASK_NOTHING_REQUIRED);
    }
    refusal = given->question->use == LANDQUESTION_ONE ? fill_one(given, out) : fill_line(given->question, out);
    if (refusal != LANDASK_FINE) {
        return refuse_question(out, refusal);
    }
    if (!buildask_question_write(into, out)) {
        return refuse_question(out, LANDASK_NOT_WRITTEN);
    }
    return LANDASK_FINE;
}

typedef struct landask_saved {
    size_t tree_len;
    size_t ahead_len;
} landask_saved;

static landask_refusal refuse_lists(const landask_list_bufs *into, landask_saved saved, landask_lists *out, landask_refusal refusal) {
    core_buf_truncate(into->tree, saved.tree_len);
    core_buf_truncate(into->ahead, saved.ahead_len);
    memset(out, 0, sizeof *out);
    return refusal;
}

static bool write_lists(const landask_list_bufs *into, landask_lists *out) {
    buildask_digest swapped;
    out->tree.kind = BUILDASK_REQUIRED;
    out->tree.use = BUILDASK_LOOK;
    out->ahead = out->tree;
    swapped = out->ahead.tree;
    out->ahead.tree = out->ahead.against;
    out->ahead.against = swapped;
    return buildask_question_write(into->tree, &out->tree) && buildask_question_write(into->ahead, &out->ahead);
}

landask_refusal landask_ask_lists(const landask_list_bufs *into, const landask_case *given, const landask_table *table,
                                  landask_lists *out) {
    landask_saved saved = {core_buf_len(into->tree), core_buf_len(into->ahead)};
    landask_refusal refusal;
    memset(out, 0, sizeof *out);
    if (given->question->use == LANDQUESTION_ONE) {
        return LANDASK_NO_LISTS_FOR_ONE;
    }
    refusal = fill_common(given, table, &out->tree);
    if (refusal != LANDASK_FINE) {
        return refuse_lists(into, saved, out, refusal);
    }
    if (!write_lists(into, out)) {
        return refuse_lists(into, saved, out, LANDASK_NOT_WRITTEN);
    }
    return LANDASK_FINE;
}

static bool list_ready(const buildask_question *asked, const buildask_answer *answer) {
    return landask_same(answer->key.bytes, asked->key.bytes) && answer->verdict == BUILDASK_GREEN && landask_is_set(&answer->log);
}

bool landask_take_lists(const landask_lists *asked, const buildask_answer *tree, const buildask_answer *ahead, landask_listed *out) {
    memset(out, 0, sizeof *out);
    if (!list_ready(&asked->tree, tree) || !list_ready(&asked->ahead, ahead)) {
        return false;
    }
    memcpy(out->targets.bytes, tree->log.bytes, sizeof out->targets.bytes);
    memcpy(out->targets_ahead.bytes, ahead->log.bytes, sizeof out->targets_ahead.bytes);
    return true;
}
