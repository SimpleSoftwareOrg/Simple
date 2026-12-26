#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/buildask/tests/buildaskkit.h"

enum { KEY_FIELDS = 18, QUESTION_LINES = 17, OTHER = BUILDASKKIT_FOREIGN };

static buildaskkit_text text;
static buildask_order order;
static buildask_order seen_order;
static buildask_question question;
static buildask_question seen;
static buildask_digest keys[KEY_FIELDS + 1];
static char lines[BUILDASKKIT_BYTES];

static void change_what(buildask_question *asked, uint32_t field) {
    switch (field) {
        case 0: asked->project = core_str_from_cstr("simpler"); break;
        case 1: asked->tree = buildaskkit_digest(OTHER); break;
        case 2: asked->against = buildaskkit_digest(OTHER); break;
        case 3: asked->kind = BUILDASK_PARENTS; break;
        case 4: asked->use = BUILDASK_LOOK; break;
        case 5: asked->modes = BUILDASK_RELEASE; break;
        case 6: asked->targets = core_str_from_cstr("//lib/a:a_test"); break;
        case 7: asked->part = 2; break;
        default: asked->parts = 3; break;
    }
}

static void change_with(buildask_question *asked, uint32_t field) {
    switch (field) {
        case 9: asked->required = buildaskkit_digest(OTHER); break;
        case 10: asked->engine = buildaskkit_digest(OTHER); break;
        case 11: asked->image = buildaskkit_digest(OTHER); break;
        case 12: asked->policy = buildaskkit_digest(OTHER); break;
        case 13: asked->wall_limit_ms++; break;
        case 14: asked->memory_limit_bytes++; break;
        case 15: asked->store = BUILDASK_STORE_NONE; break;
        case 16: asked->tree.bytes[BUILDASK_DIGEST_BYTES - 1] = 1; break;
        default: asked->targets = core_str_from_cstr("//lib/b:b_test //lib/c:c_test"); break;
    }
}

static uint32_t lines_of(core_str_t written) {
    uint32_t count = 0;
    for (size_t place = 0; place < written.len; place++) {
        count += written.ptr[place] == '\n' ? 1u : 0u;
    }
    return count;
}

static buildask_question split_question(void) {
    buildask_question split;
    buildaskkit_question(&split);
    split.targets = core_str_from_cstr("//lib/b:b_test");
    split.parts = 2;
    return split;
}

static void t_every_field_changes_the_key(ctest_t *test) {
    question = split_question();
    CHECK_EQ_U64(test, lines_of(buildaskkit_write_question(&text, &question)), QUESTION_LINES);
    keys[KEY_FIELDS] = question.key;
    for (uint32_t field = 0; field < KEY_FIELDS; field++) {
        question = split_question();
        if (field < 9u) {
            change_what(&question, field);
        } else {
            change_with(&question, field);
        }
        CHECK(test, buildaskkit_write_question(&text, &question).len > 0u);
        keys[field] = question.key;
        for (uint32_t before = 0; before < field; before++) {
            CHECK(test, memcmp(&keys[field], &keys[before], sizeof keys[field]) != 0);
        }
        CHECK(test, memcmp(&keys[field], &keys[KEY_FIELDS], sizeof keys[field]) != 0);
    }
}

static void order_from_another(uint32_t change) {
    buildaskkit_order(&order);
    order.workspace += change == 1u ? 1u : 0u;
    order.edit += change == 2u ? 1u : 0u;
    order.table = buildaskkit_digest(change == 3u ? 0 : OTHER);
    order.ended[1].edit += change == 4u ? 1u : 0u;
    order.question.asker = buildaskkit_digest(change == 5u ? 0 : OTHER);
}

static void t_a_fresh_question_has_another_key(ctest_t *test) {
    buildask_digest usual;
    buildaskkit_question(&question);
    CHECK(test, buildaskkit_write_question(&text, &question).len > 0u);
    usual = question.key;
    question.store = BUILDASK_STORE_NONE;
    CHECK(test, buildask_question_read(buildaskkit_write_question(&text, &question), &seen));
    CHECK_EQ_U64(test, seen.store, BUILDASK_STORE_NONE);
    CHECK(test, memcmp(&seen.key, &question.key, sizeof usual) == 0);
    CHECK(test, memcmp(&seen.key, &usual, sizeof usual) != 0);
}

static void t_machines_to_avoid_do_not_change_the_key(ctest_t *test) {
    static const uint64_t avoided[] = {0, 1u << 1, 1u << 3 | 1u << 7, 0xfffffffe};
    buildask_digest key;
    buildask_digest before = {{0}};
    buildaskkit_question(&question);
    CHECK(test, buildaskkit_write_question(&text, &question).len > 0u);
    key = question.key;
    for (size_t index = 0; index < sizeof avoided / sizeof avoided[0]; index++) {
        buildaskkit_order(&order);
        order.avoid = avoided[index];
        CHECK(test, buildask_order_read(buildaskkit_write_order(&text, &order), &seen_order));
        CHECK_EQ_U64(test, seen_order.avoid, avoided[index]);
        CHECK(test, memcmp(&seen_order.question.key, &key, sizeof key) == 0);
        CHECK(test, memcmp(&seen_order.digest, &before, sizeof before) != 0);
        before = seen_order.digest;
    }
}

static void t_who_asks_does_not_change_the_key(ctest_t *test) {
    buildask_digest key = {{0}};
    buildask_digest digests[6];
    for (uint32_t change = 0; change < 6u; change++) {
        order_from_another(change);
        CHECK(test, buildaskkit_write_order(&text, &order).len > 0u);
        key = change == 0u ? order.question.key : key;
        CHECK(test, memcmp(&key, &order.question.key, sizeof key) == 0);
        digests[change] = order.digest;
        for (uint32_t before = 0; before < change; before++) {
            CHECK(test, memcmp(&digests[change], &digests[before], sizeof key) != 0);
        }
    }
}

static void t_the_key_is_the_digest_of_the_lines_before_the_asker(ctest_t *test) {
    core_str_t written;
    core_str_t head;
    buildask_digest sum;
    buildaskkit_question(&question);
    written = buildaskkit_write_question(&text, &question);
    CHECK(test, core_str_split_once(written, core_str_from_cstr("asker "), &head, NULL) && head.len < sizeof lines);
    memcpy(lines, head.ptr, head.len);
    lines[head.len] = '\0';
    sum = buildaskkit_sum(lines);
    CHECK(test, memcmp(&sum, &question.key, sizeof sum) == 0);
    CHECK(test, buildask_question_read(written, &seen) && memcmp(&sum, &seen.key, sizeof sum) == 0);
    buildaskkit_order(&order);
    CHECK(test, buildaskkit_write_order(&text, &order).len > 0u);
    CHECK(test, memcmp(&sum, &order.question.key, sizeof sum) == 0);
    sum = buildaskkit_sum(core_buf_cstr(&text.into));
    CHECK(test, memcmp(&sum, &order.digest, sizeof sum) == 0);
}

CTEST_SUITE("buildask_key", {"every_field_changes_the_key", t_every_field_changes_the_key},
            {"a_fresh_question_has_another_key", t_a_fresh_question_has_another_key},
            {"machines_to_avoid_do_not_change_the_key", t_machines_to_avoid_do_not_change_the_key},
            {"who_asks_does_not_change_the_key", t_who_asks_does_not_change_the_key},
            {"the_key_is_the_digest_of_the_lines_before_the_asker", t_the_key_is_the_digest_of_the_lines_before_the_asker})
