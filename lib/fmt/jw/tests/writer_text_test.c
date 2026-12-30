#include <stdint.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "ctest/ctest.h"
#include "lib/fmt/jw/jw.h"

#define LIT(s) ((core_str_t){(s), sizeof(s) - 1})

static char g_text_out[1u << 16];
static core_buf_t g_text_b;
static json_writer_t g_text_w;

static void fresh(ctest_t *t) {
    CHECK(t, core_buf_init(&g_text_b, g_text_out, sizeof g_text_out));
    CHECK(t, json_w_init(&g_text_w, &g_text_b));
}

static void play_container(json_writer_t *w, char op) {
    if (op == 'O') json_w_begin_object(w);
    else if (op == 'o') json_w_end_object(w);
    else if (op == 'A') json_w_begin_array(w);
    else if (op == 'a') json_w_end_array(w);
}

static bool play_key_or_str(json_writer_t *w, char op) {
    static const struct { char op; bool key; const char *text; size_t len; } map[] = {
        {'k', true, "k", 1}, {'K', true, "K", 1}, {'q', true, "\n", 1},
        {'s', false, "s", 1}, {'e', false, "\n", 1}, {'m', false, "\xc3\xa9", 2}, {'z', false, "\"\\", 2}
    };
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++) {
        if (map[i].op == op) {
            core_str_t s = {map[i].text, map[i].len};
            if (map[i].key) json_w_key(w, s);
            else json_w_string(w, s);
            return true;
        }
    }
    return false;
}

static void play_scalar(json_writer_t *w, char op) {
    if (play_key_or_str(w, op)) return;
    if (op == 'i') json_w_i64(w, 1);
    else if (op == 'j') json_w_i64(w, -1);
    else if (op == 'u') json_w_u64(w, 2);
    else if (op == 't') json_w_bool(w, true);
    else if (op == 'f') json_w_bool(w, false);
    else json_w_null(w);
}

static void play(json_writer_t *w, const char *ops) {
    for (; *ops != '\0'; ops++) {
        if (*ops == 'O' || *ops == 'o' || *ops == 'A' || *ops == 'a') play_container(w, *ops);
        else play_scalar(w, *ops);
    }
}

static void num_text(json_writer_t *w, const char *text) {
    json_w_number_text(w, (core_str_t){text, strlen(text)});
}

static void step(json_writer_t *w, char op) {
    if (op == 'N') {
        num_text(w, "12");
    } else {
        char one[2] = {op, '\0'};
        play(w, one);
    }
}

void jw_test_number_text_as_a_value(ctest_t *t) {
    static const struct { const char *ops; const char *out; } c[] = {
        {"", "12"}, {"A", "[12"}, {"Ai", "[1,12"}, {"Aii", "[1,1,12"}, {"AN", "[12,12"}, {"AA", "[[12"},
        {"AAa", "[[],12"}, {"AOo", "[{},12"}, {"Ok", "{\"k\":12"}, {"OkiK", "{\"k\":1,\"K\":12"}, {"AOk", "[{\"k\":12"},
    };
    for (size_t i = 0; i < sizeof c / sizeof c[0]; i++) {
        fresh(t);
        for (const char *ops = c[i].ops; *ops != '\0'; ops++) {
            step(&g_text_w, *ops);
        }
        num_text(&g_text_w, "12");
        CHECK(t, json_w_ok(&g_text_w));
        CHECK_EQ_STR(t, core_buf_cstr(&g_text_b), c[i].out);
    }
}

static void check_num_root_and_array(ctest_t *t) {
    fresh(t);
    CHECK(t, !json_w_done(&g_text_w));
    num_text(&g_text_w, "-0.5e+10");
    CHECK(t, json_w_ok(&g_text_w));
    CHECK(t, json_w_done(&g_text_w));
    CHECK_EQ_STR(t, core_buf_cstr(&g_text_b), "-0.5e+10");
    num_text(&g_text_w, "1");
    CHECK(t, !json_w_ok(&g_text_w));
    CHECK(t, !json_w_done(&g_text_w));
    CHECK_EQ_STR(t, core_buf_cstr(&g_text_b), "-0.5e+10");
    fresh(t);
    play(&g_text_w, "A");
    num_text(&g_text_w, "1");
    num_text(&g_text_w, "2.5e3");
    json_w_i64(&g_text_w, 3);
    num_text(&g_text_w, "-0");
    play(&g_text_w, "a");
    CHECK(t, json_w_done(&g_text_w));
    CHECK_EQ_STR(t, core_buf_cstr(&g_text_b), "[1,2.5e3,3,-0]");
}

static void check_num_object_rules(ctest_t *t) {
    fresh(t);
    play(&g_text_w, "Ok");
    num_text(&g_text_w, "7");
    play(&g_text_w, "K");
    num_text(&g_text_w, "8");
    play(&g_text_w, "o");
    CHECK(t, json_w_done(&g_text_w));
    CHECK_EQ_STR(t, core_buf_cstr(&g_text_b), "{\"k\":7,\"K\":8}");
    fresh(t);
    play(&g_text_w, "Ok");
    num_text(&g_text_w, "7");
    CHECK(t, json_w_ok(&g_text_w));
    CHECK(t, !json_w_done(&g_text_w));
    num_text(&g_text_w, "8");
    CHECK(t, !json_w_ok(&g_text_w));
    CHECK_EQ_STR(t, core_buf_cstr(&g_text_b), "{\"k\":7");
    fresh(t);
    play(&g_text_w, "Ok");
    num_text(&g_text_w, "7");
    play(&g_text_w, "o");
    CHECK(t, json_w_done(&g_text_w));
    fresh(t);
    play(&g_text_w, "Ok");
    num_text(&g_text_w, "7");
    play(&g_text_w, "k");
    CHECK(t, json_w_ok(&g_text_w));
    CHECK_EQ_STR(t, core_buf_cstr(&g_text_b), "{\"k\":7,\"k\":");
}

void jw_test_number_text_root_and_what_follows(ctest_t *t) {
    check_num_root_and_array(t);
    check_num_object_rules(t);
}

static void refuse_case(ctest_t *t, const char *setup, char op) {
    char snap[64];
    fresh(t);
    for (; *setup != '\0'; setup++) {
        step(&g_text_w, *setup);
    }
    CHECK(t, json_w_ok(&g_text_w));
    size_t n = core_buf_len(&g_text_b);
    CHECK(t, n < sizeof snap);
    memcpy(snap, core_buf_cstr(&g_text_b), n);
    size_t depth = g_text_w.depth;
    bool root = g_text_w.root_done;
    step(&g_text_w, op);
    CHECK(t, !json_w_ok(&g_text_w));
    CHECK(t, !json_w_done(&g_text_w));
    CHECK_EQ_U64(t, core_buf_len(&g_text_b), n);
    CHECK_EQ_MEM(t, core_buf_cstr(&g_text_b), n, snap, n);
    CHECK_EQ_U64(t, g_text_w.depth, depth);
    CHECK_EQ_U64(t, g_text_w.root_done, root);
}

void jw_test_refused_values_write_nothing(ctest_t *t) {
    static const char *const roots[] = {"n", "i", "s", "t", "N", "Aa", "Oo"};
    static const char *const nokey[] = {"O", "Oki", "OkAa", "AOki", "OkN"};
    static const char ops[] = "tfijusemznAON";
    for (size_t i = 0; i < sizeof roots / sizeof roots[0]; i++) {
        for (size_t j = 0; ops[j] != '\0'; j++) refuse_case(t, roots[i], ops[j]);
    }
    for (size_t i = 0; i < sizeof nokey / sizeof nokey[0]; i++) {
        for (size_t j = 0; ops[j] != '\0'; j++) refuse_case(t, nokey[i], ops[j]);
    }
}

static void check_prefix_slice(ctest_t *t, const char *back, size_t n) {
    char want[16] = "\"";
    memcpy(want + 1, back, n);
    want[n + 1] = '"';
    fresh(t);
    json_w_string(&g_text_w, (core_str_t){back, n});
    CHECK(t, json_w_done(&g_text_w));
    CHECK_EQ_U64(t, core_buf_len(&g_text_b), n + 2);
    CHECK_EQ_MEM(t, core_buf_cstr(&g_text_b), n + 2, want, n + 2);
    fresh(t);
    json_w_begin_object(&g_text_w);
    json_w_key(&g_text_w, (core_str_t){back, n});
    CHECK(t, json_w_ok(&g_text_w));
    CHECK_EQ_U64(t, core_buf_len(&g_text_b), n + 4);
    CHECK_EQ_MEM(t, core_buf_cstr(&g_text_b) + 1, n + 2, want, n + 2);
}

void jw_test_string_and_key_end_at_the_length(ctest_t *t) {
    static const char back[] = "abcdefgh";
    static const char esc[] = "ab\"cd\\ef\n";
    static const struct { size_t len; const char *want; } cuts[] = {
        {3, "\"ab\\\"\""}, {5, "\"ab\\\"cd\""}, {6, "\"ab\\\"cd\\\\\""}, {8, "\"ab\\\"cd\\\\ef\""}
    };
    for (size_t n = 0; n <= 7; n++) check_prefix_slice(t, back, n);
    for (size_t i = 0; i < sizeof cuts / sizeof cuts[0]; i++) {
        fresh(t);
        json_w_string(&g_text_w, (core_str_t){esc, cuts[i].len});
        CHECK_EQ_STR(t, core_buf_cstr(&g_text_b), cuts[i].want);
    }
}

static void check_utf8_complete(ctest_t *t, const char *p, size_t len) {
    char want[16] = "\"";
    memcpy(want + 1, p, len);
    want[len + 1] = '"';
    fresh(t);
    json_w_string(&g_text_w, (core_str_t){p, len});
    CHECK(t, json_w_done(&g_text_w));
    CHECK_EQ_MEM(t, core_buf_cstr(&g_text_b), len + 2, want, len + 2);
    fresh(t);
    json_w_begin_object(&g_text_w);
    json_w_key(&g_text_w, (core_str_t){p, len});
    CHECK(t, json_w_ok(&g_text_w));
}

static void check_utf8_cut(ctest_t *t, const char *p, size_t len) {
    fresh(t);
    json_w_begin_array(&g_text_w);
    json_w_string(&g_text_w, (core_str_t){p, len});
    CHECK(t, !json_w_ok(&g_text_w));
    CHECK_EQ_STR(t, core_buf_cstr(&g_text_b), "[");
    fresh(t);
    json_w_string(&g_text_w, (core_str_t){p, len});
    CHECK(t, !json_w_ok(&g_text_w));
    CHECK_EQ_U64(t, core_buf_len(&g_text_b), 0);
    fresh(t);
    json_w_begin_object(&g_text_w);
    json_w_key(&g_text_w, (core_str_t){p, len});
    CHECK(t, !json_w_ok(&g_text_w));
    CHECK_EQ_STR(t, core_buf_cstr(&g_text_b), "{");
}

void jw_test_utf8_sequence_at_the_end(ctest_t *t) {
    static const char two[] = "abc\xc3\xa9zzzz";
    static const char three[] = "abc\xe2\x82\xaczzzz";
    static const char four[] = "abc\xf0\x9f\x98\x80zzzz";
    static const struct { const char *p; size_t seq; } c[] = {{two, 2}, {three, 3}, {four, 4}};
    for (size_t i = 0; i < 3; i++) {
        check_utf8_complete(t, c[i].p, 3 + c[i].seq);
        for (size_t cut = 1; cut < c[i].seq; cut++) check_utf8_cut(t, c[i].p, 3 + c[i].seq - cut);
    }
}
