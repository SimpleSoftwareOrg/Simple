#include "lib/fmt/landask/src/landask_internal.h"

#include <string.h>

static landask_field differs(const landask_case *given, const landask_reply *reply) {
    const landquestion *question = given->question;
    const landask_found *found = reply->found;
    const bool holds[LANDASK_FIELDS] = {
        [LANDASK_HOLDS] = true,
        [LANDASK_KEY] = landask_same(reply->answer->key.bytes, reply->asked->key.bytes),
        [LANDASK_ASKER] = landask_same(reply->asked->asker.bytes, question->digest.bytes),
        [LANDASK_TARGET_COUNT] = found->target_count == question->target_count,
        [LANDASK_TARGETS] = landask_same(found->targets.bytes, question->targets.bytes),
        [LANDASK_CHECKS] = found->required_checks == question->required_checks_ahead,
        [LANDASK_GONE_COUNT] = found->gone_count == question->gone_count,
        [LANDASK_GONE] = landask_same(found->gone.bytes, question->gone.bytes),
        [LANDASK_RULES] = landask_same(found->rules.bytes, question->rules_ahead.bytes),
        [LANDASK_JUDGE] = landask_same(found->judge.bytes, question->judge.bytes),
    };
    for (landask_field field = LANDASK_KEY; field < LANDASK_FIELDS; field++) {
        if (!holds[field]) return field;
    }
    return LANDASK_HOLDS;
}

static void clear_counts(buildask_answer *out, landask_field field) {
    out->verdict = BUILDASK_NOT_PROVEN;
    out->not_covered = core_str_from_cstr(landask_field_text(field));
    out->required = 0;
    out->covered = 0;
    out->red = 0;
    out->ran = 0;
    out->stored = 0;
    out->touched = 0;
    out->check_count = 0;
    out->first_red_ms = 0;
}

landask_field landask_answer(const landask_case *given, const landask_reply *reply, buildask_answer *out) {
    landask_field field = differs(given, reply);
    *out = *reply->answer;
    out->key = given->key;
    memcpy(out->asker.bytes, given->question->digest.bytes, sizeof out->asker.bytes);
    if (field != LANDASK_HOLDS) {
        clear_counts(out, field);
    }
    return field;
}
