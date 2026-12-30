#include <string.h>

#include "lib/fmt/buildask/src/buildask_fields.h"
#include "lib/fmt/buildask/src/buildask_list.h"
#include "lib/fmt/sha256/sha256.h"

#define BUILDASK_COUNT(list) (sizeof(list) / sizeof((list)[0]))

static const char *const buildask_kinds[] = {"folder", "parents", "whole", "required"};
static const char *const buildask_uses[] = {"look", "land"};
static const char *const buildask_stores[] = {"any", "none"};
static const char *const buildask_modes[] = {"release", "san", "release+san", "fuzz", "release+fuzz", "san+fuzz", "release+san+fuzz"};

static const buildask_field buildask_key_fields[] = {
    {"build question 2\nproject ", offsetof(buildask_question, project), BUILDASK_PROJECT_BYTES, NULL, BUILDASK_AS_NAME, false},
    {"tree ", offsetof(buildask_question, tree), 0, NULL, BUILDASK_AS_DIGEST, false},
    {"against ", offsetof(buildask_question, against), 0, NULL, BUILDASK_AS_DIGEST, false},
    {"kind ", offsetof(buildask_question, kind), BUILDASK_COUNT(buildask_kinds), buildask_kinds, BUILDASK_AS_WORD, false},
    {"use ", offsetof(buildask_question, use), BUILDASK_COUNT(buildask_uses), buildask_uses, BUILDASK_AS_WORD, false},
    {"modes ", offsetof(buildask_question, modes), BUILDASK_COUNT(buildask_modes), buildask_modes, BUILDASK_AS_WORD, false},
    {"targets ", offsetof(buildask_question, targets), SIZE_MAX, NULL, BUILDASK_AS_TEXT, false},
    {"part ", offsetof(buildask_question, part), 0, NULL, BUILDASK_AS_NUMBER, true},
    {"of ", offsetof(buildask_question, parts), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"required ", offsetof(buildask_question, required), 0, NULL, BUILDASK_AS_DIGEST, false},
    {"engine ", offsetof(buildask_question, engine), 0, NULL, BUILDASK_AS_DIGEST, false},
    {"image ", offsetof(buildask_question, image), 0, NULL, BUILDASK_AS_DIGEST, false},
    {"policy ", offsetof(buildask_question, policy), 0, NULL, BUILDASK_AS_DIGEST, false},
    {"wall ", offsetof(buildask_question, wall_limit_ms), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"memory ", offsetof(buildask_question, memory_limit_bytes), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"store ", offsetof(buildask_question, store), BUILDASK_COUNT(buildask_stores), buildask_stores, BUILDASK_AS_WORD, false},
};
static const buildask_field buildask_asker_fields[] = {
    {"asker ", offsetof(buildask_question, asker), 0, NULL, BUILDASK_AS_DIGEST, false},
};
static const buildask_field buildask_order_fields[] = {
    {"build order 2\nworkspace ", offsetof(buildask_order, workspace), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"edit ", offsetof(buildask_order, edit), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"table ", offsetof(buildask_order, table), 0, NULL, BUILDASK_AS_DIGEST, false},
    {"avoid ", offsetof(buildask_order, avoid), 0, NULL, BUILDASK_AS_NUMBER, false},
    {"ended ", offsetof(buildask_order, ended_count), 0, NULL, BUILDASK_AS_NUMBER, false},
};
static const buildask_field buildask_ended_fields[] = {
    {"gone ", offsetof(buildask_ended, workspace), 0, NULL, BUILDASK_AS_NUMBER, true},
    {"edit ", offsetof(buildask_ended, edit), 0, NULL, BUILDASK_AS_NUMBER, false},
};

static const buildask_line buildask_key_line = {buildask_key_fields, BUILDASK_COUNT(buildask_key_fields)};
static const buildask_line buildask_asker_line = {buildask_asker_fields, BUILDASK_COUNT(buildask_asker_fields)};
static const buildask_line buildask_order_line = {buildask_order_fields, BUILDASK_COUNT(buildask_order_fields)};
static const buildask_line buildask_ended_line = {buildask_ended_fields, BUILDASK_COUNT(buildask_ended_fields)};

static bool buildask_parts_valid(const buildask_question *question) {
    return question->part >= 1u && question->part <= question->parts && question->parts <= BUILDASK_PARTS
        && (question->parts == 1u || question->targets.len > 0u);
}

static bool buildask_question_valid(const buildask_question *question) {
    bool finds = question->kind == BUILDASK_REQUIRED;
    if (finds && (question->targets.len > 0u || question->parts != 1u)) {
        return false;
    }
    return buildask_digest_set(&question->tree) && buildask_digest_set(&question->engine) && buildask_digest_set(&question->image)
        && buildask_digest_set(&question->required) != finds && buildask_parts_valid(question) && buildask_list_valid(question->targets);
}

static bool buildask_question_put(core_buf_t *into, buildask_question *question) {
    size_t before = core_buf_len(into);
    if (!buildask_question_valid(question) || !buildask_put(into, question, buildask_key_line)) {
        return false;
    }
    return sha256_of(core_buf_cstr(into) + before, core_buf_len(into) - before, question->key.bytes)
        && buildask_put(into, question, buildask_asker_line);
}

static bool buildask_question_take(core_str_t text, buildask_question *question) {
    core_str_t rest = text;
    return buildask_take(&rest, question, buildask_key_line) && sha256_of(text.ptr, text.len - rest.len, question->key.bytes)
        && buildask_take(&rest, question, buildask_asker_line) && rest.len == 0u && buildask_question_valid(question);
}

bool buildask_question_write(core_buf_t *into, buildask_question *question) {
    size_t before = core_buf_len(into);
    bool written = buildask_question_put(into, question);
    if (!written) {
        core_buf_truncate(into, before);
    }
    return written;
}

bool buildask_question_read(core_str_t text, buildask_question *question) {
    bool taken;
    memset(question, 0, sizeof *question);
    taken = buildask_question_take(text, question);
    if (!taken) {
        memset(question, 0, sizeof *question);
    }
    return taken;
}

static bool buildask_order_valid(const buildask_order *order) {
    return order->ended_count <= BUILDASK_ENDED && (order->avoid & 1u) == 0u && order->avoid >> BUILDASK_AVOIDABLE <= 1u;
}

static bool buildask_order_put(core_buf_t *into, buildask_order *order) {
    size_t before = core_buf_len(into);
    if (!buildask_order_valid(order) || !buildask_put(into, order, buildask_order_line)) {
        return false;
    }
    for (uint64_t row = 0; row < order->ended_count; row++) {
        if (!buildask_put(into, &order->ended[row], buildask_ended_line)) {
            return false;
        }
    }
    return buildask_question_put(into, &order->question)
        && sha256_of(core_buf_cstr(into) + before, core_buf_len(into) - before, order->digest.bytes);
}

static bool buildask_order_take(core_str_t text, buildask_order *order) {
    core_str_t rest = text;
    if (!buildask_take(&rest, order, buildask_order_line) || !buildask_order_valid(order)) {
        return false;
    }
    for (uint64_t row = 0; row < order->ended_count; row++) {
        if (!buildask_take(&rest, &order->ended[row], buildask_ended_line)) {
            return false;
        }
    }
    return buildask_question_take(rest, &order->question) && sha256_of(text.ptr, text.len, order->digest.bytes);
}

bool buildask_order_write(core_buf_t *into, buildask_order *order) {
    size_t before = core_buf_len(into);
    bool written = buildask_order_put(into, order);
    if (!written) {
        core_buf_truncate(into, before);
    }
    return written;
}

bool buildask_order_read(core_str_t text, buildask_order *order) {
    bool taken;
    memset(order, 0, sizeof *order);
    taken = buildask_order_take(text, order);
    if (!taken) {
        memset(order, 0, sizeof *order);
    }
    return taken;
}
