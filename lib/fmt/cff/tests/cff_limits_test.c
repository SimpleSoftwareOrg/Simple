#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/cff/cff.h"
#include "lib/fmt/cff/tests/cff_builder.h"

static uint8_t limits_large_buf[4194305];
static uint8_t limits_small_buf[8192];
static uint8_t limits_prog_buf[4096];
static cff_bytes_t limits_glyphs[65535];
static cff_face_t limits_face;
static cff_outline_t limits_outline;
static const uint8_t LIMITS_SPACE[1] = {14};

static cff_rc_t limits_run(const uint8_t *program, size_t program_len) {
    cff_bytes_t glyph = {program, program_len};
    cff_table_cfg_t cfg = cff_default_cfg(&glyph, 1u);
    cfg.idx_off_size = (program_len > 200u) ? 2u : 1u;
    cff_buf_t buf;
    cff_buf_init(&buf, limits_small_buf, sizeof limits_small_buf);
    if (!cff_build_table(&buf, &cfg)) {
        return CFF_ARG;
    }
    cff_rc_t open_rc = cff_open(&limits_face, buf.bytes, buf.length);
    if (open_rc != CFF_OK) {
        return open_rc;
    }
    limits_outline.count = 9u;
    return cff_outline(&limits_face, 0u, &limits_outline);
}

static void cff_test_subr_bias_thresholds(ctest_t *test) {
    CHECK_EQ_I64(test, cff_subr_bias(0u), 107);
    CHECK_EQ_I64(test, cff_subr_bias(1239u), 107);
    CHECK_EQ_I64(test, cff_subr_bias(1240u), 1131);
    CHECK_EQ_I64(test, cff_subr_bias(33899u), 1131);
    CHECK_EQ_I64(test, cff_subr_bias(33900u), 32768);
    CHECK_EQ_I64(test, cff_subr_bias(65535u), 32768);
}

static void cff_test_table_size_limit(ctest_t *test) {
    cff_bytes_t glyph = {LIMITS_SPACE, sizeof LIMITS_SPACE};
    cff_buf_t buf;
    cff_buf_init(&buf, limits_large_buf, sizeof limits_large_buf);
    CHECK(test, cff_build_simple_table(&buf, &glyph, 1u));
    memset(limits_large_buf + buf.length, 0, sizeof limits_large_buf - buf.length);
    CHECK_EQ_I64(test, cff_open(&limits_face, limits_large_buf, 4194304u), 0);
    CHECK_EQ_I64(test, cff_outline(&limits_face, 0u, &limits_outline), 1);
    CHECK_EQ_I64(test, cff_open(&limits_face, limits_large_buf, 4194305u), 4);
}

static void cff_test_max_glyph_count(ctest_t *test) {
    for (size_t slot = 0; slot < 65535u; slot++) {
        limits_glyphs[slot].data = LIMITS_SPACE;
        limits_glyphs[slot].length = 1u;
    }
    cff_table_cfg_t cfg = cff_default_cfg(limits_glyphs, 65535u);
    cfg.idx_off_size = 3u;
    cff_buf_t buf;
    cff_buf_init(&buf, limits_large_buf, sizeof limits_large_buf);
    CHECK(test, cff_build_table(&buf, &cfg));
    CHECK_EQ_I64(test, cff_open(&limits_face, buf.bytes, buf.length), 0);
    CHECK_EQ_I64(test, cff_outline(&limits_face, 65534u, &limits_outline), 1);
    CHECK_EQ_I64(test, cff_outline(&limits_face, 65535u, &limits_outline), 20);
}

static void cff_test_steps_limit_at_and_past(ctest_t *test) {
    cff_buf_t prog;
    cff_buf_init(&prog, limits_prog_buf, sizeof limits_prog_buf);
    cff_buf_byte(&prog, 139u);
    cff_buf_byte(&prog, 139u);
    cff_buf_byte(&prog, 21u);
    for (uint32_t step = 0; step < 1023u; step++) {
        cff_buf_byte(&prog, 140u);
        cff_buf_byte(&prog, 6u);
    }
    cff_buf_byte(&prog, 14u);
    CHECK(test, !prog.overflow);
    CHECK_EQ_I64(test, limits_run(prog.bytes, prog.length), 0);
    CHECK_EQ_U64(test, limits_outline.count, 1024u);

    prog.length -= 1u;
    cff_buf_byte(&prog, 140u);
    cff_buf_byte(&prog, 6u);
    cff_buf_byte(&prog, 14u);
    CHECK_EQ_I64(test, limits_run(prog.bytes, prog.length), 31);
    CHECK_EQ_U64(test, limits_outline.count, 0u);
}

static void cff_test_stack_limit_at_and_past(ctest_t *test) {
    cff_buf_t prog;
    cff_buf_init(&prog, limits_prog_buf, sizeof limits_prog_buf);
    for (uint32_t slot = 0; slot < 48u; slot++) {
        cff_buf_byte(&prog, 140u);
    }
    cff_buf_byte(&prog, 1u);
    cff_buf_byte(&prog, 14u);
    CHECK_EQ_I64(test, limits_run(prog.bytes, prog.length), 1);

    cff_buf_init(&prog, limits_prog_buf, sizeof limits_prog_buf);
    for (uint32_t slot = 0; slot < 49u; slot++) {
        cff_buf_byte(&prog, 140u);
    }
    cff_buf_byte(&prog, 14u);
    CHECK_EQ_I64(test, limits_run(prog.bytes, prog.length), 21);
    CHECK_EQ_U64(test, limits_outline.count, 0u);
}

static void cff_test_subr_depth_ten_and_eleven(ctest_t *test) {
    uint8_t chains[11][3];
    cff_bytes_t gsubrs[11];
    for (uint32_t slot = 0; slot < 11u; slot++) {
        if (slot == 0u) {
            chains[slot][0] = 11u;
            gsubrs[slot] = (cff_bytes_t){chains[slot], 1u};
        } else {
            chains[slot][0] = (uint8_t)(32u + (slot - 1u));
            chains[slot][1] = 29u;
            chains[slot][2] = 11u;
            gsubrs[slot] = (cff_bytes_t){chains[slot], 3u};
        }
    }
    const uint8_t call_ten[] = {41, 29, 14};
    const uint8_t call_eleven[] = {42, 29, 14};
    cff_bytes_t glyphs[2] = {{call_ten, sizeof call_ten}, {call_eleven, sizeof call_eleven}};
    cff_table_cfg_t cfg = cff_default_cfg(glyphs, 2u);
    cfg.gsubrs = gsubrs;
    cfg.gsubr_count = 11u;
    cff_buf_t buf;
    cff_buf_init(&buf, limits_small_buf, sizeof limits_small_buf);
    CHECK(test, cff_build_table(&buf, &cfg));
    CHECK_EQ_I64(test, cff_open(&limits_face, buf.bytes, buf.length), 0);
    CHECK_EQ_I64(test, cff_outline(&limits_face, 0u, &limits_outline), 1);
    CHECK_EQ_I64(test, cff_outline(&limits_face, 1u, &limits_outline), 27);
    CHECK_EQ_U64(test, limits_outline.count, 0u);
}

static cff_rc_t limits_open_subrs(const cff_bytes_t *glyphs, size_t glyph_count) {
    const uint8_t self_call[] = {32, 29, 11};
    const uint8_t mut_global[] = {32, 10, 11};
    const uint8_t mut_local[] = {33, 29, 11};
    cff_bytes_t gsubrs[2] = {{self_call, sizeof self_call}, {mut_global, sizeof mut_global}};
    cff_bytes_t lsubrs[1] = {{mut_local, sizeof mut_local}};
    cff_table_cfg_t cfg = cff_default_cfg(glyphs, glyph_count);
    cfg.empty_private = false;
    cfg.has_local_subrs = true;
    cfg.gsubrs = gsubrs;
    cfg.gsubr_count = 2u;
    cfg.lsubrs = lsubrs;
    cfg.lsubr_count = 1u;
    cff_buf_t buf;
    cff_buf_init(&buf, limits_small_buf, sizeof limits_small_buf);
    if (!cff_build_table(&buf, &cfg)) {
        return CFF_ARG;
    }
    return cff_open(&limits_face, buf.bytes, buf.length);
}

static void cff_test_subr_recursion(ctest_t *test) {
    const uint8_t glyph_self[] = {32, 29, 14};
    const uint8_t glyph_mut[] = {33, 29, 14};
    cff_bytes_t glyphs[2] = {{glyph_self, sizeof glyph_self}, {glyph_mut, sizeof glyph_mut}};
    CHECK_EQ_I64(test, limits_open_subrs(glyphs, 2u), 0);
    CHECK_EQ_I64(test, cff_outline(&limits_face, 0u, &limits_outline), 28);
    CHECK_EQ_I64(test, cff_outline(&limits_face, 1u, &limits_outline), 28);
}

static void cff_test_subr_bad_calls(ctest_t *test) {
    const uint8_t glyph_top_ret[] = {11};
    const uint8_t glyph_frac[] = {255, 0, 1, 0x80, 0, 29, 14};
    const uint8_t glyph_oob[] = {140, 29, 14};
    cff_bytes_t glyphs[3] = {
        {glyph_top_ret, sizeof glyph_top_ret},
        {glyph_frac, sizeof glyph_frac},
        {glyph_oob, sizeof glyph_oob}
    };
    CHECK_EQ_I64(test, limits_open_subrs(glyphs, 3u), 0);
    CHECK_EQ_I64(test, cff_outline(&limits_face, 0u, &limits_outline), 29);
    CHECK_EQ_I64(test, cff_outline(&limits_face, 1u, &limits_outline), 26);
    CHECK_EQ_I64(test, cff_outline(&limits_face, 2u, &limits_outline), 26);
}

static uint8_t limits_ops_leaf[255];
static uint8_t limits_ops_caller[512];
static uint8_t limits_ops_exact[256];
static uint8_t limits_ops_over[257];

static void cff_test_ops_limit_65536_and_65537(ctest_t *test) {
    memset(limits_ops_leaf, 19u, 254u);
    limits_ops_leaf[254] = 11u;
    size_t pos = 0u;
    for (uint32_t slot = 0; slot < 255u; slot++) {
        limits_ops_caller[pos++] = 32u;
        limits_ops_caller[pos++] = 29u;
    }
    limits_ops_caller[pos++] = 11u;
    cff_bytes_t gsubrs[2] = {{limits_ops_leaf, sizeof limits_ops_leaf}, {limits_ops_caller, pos}};
    limits_ops_exact[0] = 33u;
    limits_ops_exact[1] = 29u;
    memset(limits_ops_exact + 2u, 19u, 253u);
    limits_ops_exact[255] = 14u;
    memcpy(limits_ops_over, limits_ops_exact, 255u);
    limits_ops_over[255] = 19u;
    limits_ops_over[256] = 14u;
    cff_bytes_t glyphs[2] = {{limits_ops_exact, sizeof limits_ops_exact}, {limits_ops_over, sizeof limits_ops_over}};
    cff_table_cfg_t cfg = cff_default_cfg(glyphs, 2u);
    cfg.idx_off_size = 2u;
    cfg.gsubrs = gsubrs;
    cfg.gsubr_count = 2u;
    cff_buf_t buf;
    cff_buf_init(&buf, limits_small_buf, sizeof limits_small_buf);
    CHECK(test, cff_build_table(&buf, &cfg));
    CHECK_EQ_I64(test, cff_open(&limits_face, buf.bytes, buf.length), 0);
    CHECK_EQ_I64(test, cff_outline(&limits_face, 0u, &limits_outline), 1);
    CHECK_EQ_I64(test, cff_outline(&limits_face, 1u, &limits_outline), 30);
}

static void cff_test_hint_limit_96_and_97(ctest_t *test) {
    cff_buf_t prog;
    cff_buf_init(&prog, limits_prog_buf, sizeof limits_prog_buf);
    for (uint32_t batch = 0; batch < 4u; batch++) {
        for (uint32_t slot = 0; slot < 48u; slot++) {
            cff_buf_byte(&prog, 140u);
        }
        cff_buf_byte(&prog, 18u);
    }
    cff_buf_byte(&prog, 19u);
    for (uint32_t mask = 0; mask < 12u; mask++) {
        cff_buf_byte(&prog, 0xFFu);
    }
    cff_buf_byte(&prog, 14u);
    CHECK_EQ_I64(test, limits_run(prog.bytes, prog.length), 1);

    cff_buf_init(&prog, limits_prog_buf, sizeof limits_prog_buf);
    for (uint32_t batch = 0; batch < 4u; batch++) {
        for (uint32_t slot = 0; slot < 48u; slot++) {
            cff_buf_byte(&prog, 140u);
        }
        cff_buf_byte(&prog, 18u);
    }
    cff_buf_byte(&prog, 140u);
    cff_buf_byte(&prog, 140u);
    cff_buf_byte(&prog, 18u);
    cff_buf_byte(&prog, 14u);
    CHECK_EQ_I64(test, limits_run(prog.bytes, prog.length), 32);
}

static void cff_test_coord_overflow(ctest_t *test) {
    const uint8_t pos_over[] = {28, 0x7F, 0xFF, 22, 140, 6, 14};
    CHECK_EQ_I64(test, limits_run(pos_over, sizeof pos_over), 33);
    CHECK_EQ_U64(test, limits_outline.count, 0u);
    const uint8_t neg_over[] = {28, 0x80, 0x00, 22, 138, 6, 14};
    CHECK_EQ_I64(test, limits_run(neg_over, sizeof neg_over), 33);
    const uint8_t frac_pos[] = {255, 0x7F, 0xFF, 0xFF, 0xFF, 22, 255, 0, 0, 0, 1, 6, 14};
    CHECK_EQ_I64(test, limits_run(frac_pos, sizeof frac_pos), 33);
    const uint8_t frac_neg[] = {255, 0x80, 0, 0, 0, 22, 255, 0xFF, 0xFF, 0xFF, 0xFF, 6, 14};
    CHECK_EQ_I64(test, limits_run(frac_neg, sizeof frac_neg), 33);
    const uint8_t curve_over[] = {
        28, 0x7F, 0xFF, 22, 140, 139, 139, 139, 139, 139, 8, 14
    };
    CHECK_EQ_I64(test, limits_run(curve_over, sizeof curve_over), 33);
}

static void cff_test_refused_ops_seac_and_missing_endchar(ctest_t *test) {
    const uint8_t seac_four[] = {139, 139, 139, 139, 14};
    const uint8_t seac_five[] = {139, 139, 139, 139, 139, 14};
    const uint8_t missing_end[] = {139, 139, 21};
    const uint8_t no_move_line[] = {140, 6, 14};
    const uint8_t stem_after_move[] = {139, 22, 140, 140, 1, 14};
    CHECK_EQ_I64(test, limits_run(seac_four, sizeof seac_four), 25);
    CHECK_EQ_I64(test, limits_run(seac_five, sizeof seac_five), 25);
    CHECK_EQ_I64(test, limits_run(missing_end, sizeof missing_end), 34);
    CHECK_EQ_I64(test, limits_run(no_move_line, sizeof no_move_line), 24);
    CHECK_EQ_I64(test, limits_run(stem_after_move, sizeof stem_after_move), 24);

    const uint8_t bad_two[] = {0, 3, 4, 5, 9, 10, 11, 12, 14, 15, 18, 20, 21, 22, 23, 24, 26, 27, 28, 29, 30};
    for (size_t slot = 0; slot < sizeof bad_two; slot++) {
        const uint8_t prog[3] = {12u, bad_two[slot], 14u};
        CHECK_EQ_I64(test, limits_run(prog, sizeof prog), 23);
    }
    const uint8_t bad_one[] = {0, 2, 9, 13, 15, 16, 17};
    for (size_t slot = 0; slot < sizeof bad_one; slot++) {
        const uint8_t prog[2] = {bad_one[slot], 14u};
        CHECK_EQ_I64(test, limits_run(prog, sizeof prog), 23);
    }
}

static cff_bytes_t limits_global_items[1240];
static cff_bytes_t limits_local_items[1240];

static void limits_fill_call_targets(void) {
    static const uint8_t return_only[] = {11};
    static const uint8_t line_right[] = {149, 139, 5, 11};
    static const uint8_t line_up[] = {139, 149, 5, 11};
    for (size_t slot = 0; slot < 1240u; slot++) {
        limits_global_items[slot] = (cff_bytes_t){return_only, sizeof return_only};
        limits_local_items[slot] = limits_global_items[slot];
    }
    limits_global_items[0] = (cff_bytes_t){line_up, sizeof line_up};
    limits_local_items[0] = (cff_bytes_t){line_right, sizeof line_right};
}

static cff_rc_t limits_run_biased_calls(cff_bytes_t glyph, size_t global_count, size_t local_count) {
    limits_fill_call_targets();
    cff_table_cfg_t cfg = cff_default_cfg(&glyph, 1u);
    cfg.idx_off_size = 2u;
    cfg.empty_private = false;
    cfg.has_local_subrs = true;
    cfg.gsubrs = limits_global_items;
    cfg.gsubr_count = global_count;
    cfg.lsubrs = limits_local_items;
    cfg.lsubr_count = local_count;
    cff_buf_t buf;
    cff_buf_init(&buf, limits_large_buf, sizeof limits_large_buf);
    if (!cff_build_table(&buf, &cfg)) {
        return CFF_ARG;
    }
    cff_rc_t open_rc = cff_open(&limits_face, buf.bytes, buf.length);
    if (open_rc != CFF_OK) {
        return open_rc;
    }
    return cff_outline(&limits_face, 0u, &limits_outline);
}

static void limits_check_two_lines(ctest_t *test) {
    CHECK_EQ_U64(test, limits_outline.count, 3u);
    CHECK_EQ_I64(test, limits_outline.steps[1].points[0].coord_x, 2560);
    CHECK_EQ_I64(test, limits_outline.steps[1].points[0].coord_y, 0);
    CHECK_EQ_I64(test, limits_outline.steps[2].points[0].coord_x, 2560);
    CHECK_EQ_I64(test, limits_outline.steps[2].points[0].coord_y, 2560);
}

static void cff_test_calls_use_the_bias_of_their_own_index(ctest_t *test) {
    static const uint8_t wide_local[] = {139, 139, 21, 254, 255, 10, 32, 29, 14};
    static const uint8_t wide_global[] = {139, 139, 21, 32, 10, 254, 255, 29, 14};
    const cff_bytes_t local_glyph = {wide_local, sizeof wide_local};
    const cff_bytes_t global_glyph = {wide_global, sizeof wide_global};
    CHECK_EQ_I64(test, limits_run_biased_calls(local_glyph, 1u, 1240u), 0);
    limits_check_two_lines(test);
    CHECK_EQ_I64(test, limits_run_biased_calls(global_glyph, 1240u, 1u), 0);
    limits_check_two_lines(test);
}

CTEST_SUITE("cff_limits",
    {"calls_use_the_bias_of_their_own_index", cff_test_calls_use_the_bias_of_their_own_index},
    {"subr_bias_thresholds", cff_test_subr_bias_thresholds},
    {"table_size_limit", cff_test_table_size_limit},
    {"max_glyph_count", cff_test_max_glyph_count},
    {"steps_limit_at_and_past", cff_test_steps_limit_at_and_past},
    {"stack_limit_at_and_past", cff_test_stack_limit_at_and_past},
    {"subr_depth_ten_and_eleven", cff_test_subr_depth_ten_and_eleven},
    {"subr_recursion", cff_test_subr_recursion},
    {"subr_bad_calls", cff_test_subr_bad_calls},
    {"ops_limit_65536_and_65537", cff_test_ops_limit_65536_and_65537},
    {"hint_limit_96_and_97", cff_test_hint_limit_96_and_97},
    {"coord_overflow", cff_test_coord_overflow},
    {"refused_ops_seac_and_missing_endchar", cff_test_refused_ops_seac_and_missing_endchar})
