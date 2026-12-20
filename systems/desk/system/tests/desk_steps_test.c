#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/desk/system/tests/desk_sys_kit.h"

enum {
    DSTEP_SITE = 1,
    DSTEP_PB_SEED = 17,
    DSTEP_CONTENT_SEED = 41,
    DSTEP_PROP_TRIALS = 16,
    DSTEP_PROP_STEPS = 8
};

static desk_sys_kit dstep_kit;
static _Alignas(8) unsigned char dstep_pack[8192];
static work_step dstep_steps[DSTEP_PROP_STEPS];

static uint64_t dstep_rng_next(uint64_t *state) {
    uint64_t value = *state + UINT64_C(0x9E3779B97F4A7C15);
    *state = value;
    value = (value ^ (value >> 30u)) * UINT64_C(0xBF58476D1CE4E5B9);
    value = (value ^ (value >> 27u)) * UINT64_C(0x94D049BB133111EB);
    return value ^ (value >> 31u);
}

static void dstep_init(work_step *step, uint8_t kind, uint32_t pos_x, uint32_t pos_y) {
    memset(step, 0, sizeof *step);
    step->kind = kind;
    step->cap_ticks = 10u;
    step->pos_x = pos_x;
    step->pos_y = pos_y;
}

static void dstep_set_ref(work_step *step, const char *text) {
    size_t len = strlen(text);
    if (len >= WORK_NAME_BYTES) len = WORK_NAME_BYTES - 1u;
    memcpy(step->text_ref, text, len);
}

static bool dstep_setup(const work_step *steps, uint16_t count, uint16_t gate_step) {
    work_playbook_loaded header = {0};
    work_site_rest_set rest = {.warning_rest_s = 3600u, .other_rest_s = 0u, .run_gap_s = 0u};
    uint32_t bytes;
    if (!desk_sys_kit_open(&dstep_kit)) return false;
    if (!desk_sys_kit_unlock_site(&dstep_kit, DSTEP_SITE, DSTEP_PB_SEED)) return false;
    if (!desk_sys_kit_configure_guest(&dstep_kit, 64u, 8u, 4u)) return false;
    if (!desk_sys_kit_step(&dstep_kit, WORK_SITE_REST_SET, &rest, sizeof rest)) return false;
    desk_sys_kit_fill(header.playbook_hash, WORK_HASH_BYTES, DSTEP_PB_SEED);
    header.wait_budget_ticks = 200u;
    header.step_cap = 32u;
    header.step_count = count;
    header.gate_step = gate_step;
    bytes = run_pack_playbook(&header, steps, dstep_pack, sizeof dstep_pack);
    return bytes != 0u && desk_sys_kit_step(&dstep_kit, WORK_PLAYBOOK_LOADED, dstep_pack, bytes);
}

static bool dstep_start(uint8_t flags) {
    work_run_wanted wanted = {0};
    desk_sys_kit_fill(wanted.job_id, WORK_JOB_ID_BYTES, 1u);
    desk_sys_kit_fill(wanted.pub_id, WORK_PUB_ID_BYTES, 2u);
    desk_sys_kit_fill(wanted.playbook_hash, WORK_HASH_BYTES, DSTEP_PB_SEED);
    desk_sys_kit_fill(wanted.content_hash, WORK_HASH_BYTES, DSTEP_CONTENT_SEED);
    wanted.site_id = DSTEP_SITE;
    wanted.flags = flags;
    return desk_sys_kit_step(&dstep_kit, WORK_RUN_WANTED, &wanted, sizeof wanted);
}

static bool dstep_tick(uint32_t count) {
    work_tick tick = {.count = count};
    return desk_sys_kit_step(&dstep_kit, WORK_TICK, &tick, sizeof tick);
}

static bool dstep_finish_step(uint8_t kind, uint8_t frame_seed) {
    if (kind != WORK_STEP_WAIT) {
        if (!desk_sys_kit_drain_input(&dstep_kit)) return false;
        if (!run_is_active(desk_sys_kit_run(&dstep_kit))) return true;
        if (!dstep_tick(1u)) return false;
    }
    if (!desk_sys_kit_answer_screen(&dstep_kit, frame_seed)) return false;
    return desk_sys_kit_answer_verify(&dstep_kit, WORK_VERIFY_YES);
}

static void dstep_check_key_pair(ctest_t *test, uint32_t pos, uint16_t key_code) {
    const desk_kit_driver_ev *down = &dstep_kit.drv_trace[pos];
    const desk_kit_driver_ev *released = &dstep_kit.drv_trace[pos + 1u];
    CHECK_EQ_U64(test, down->kind, 4126);
    CHECK_EQ_U64(test, down->key_code, key_code);
    CHECK_EQ_U64(test, down->pressed, 1);
    CHECK(test, down->delay_us >= 20000u && down->delay_us <= 85000u);
    CHECK_EQ_U64(test, released->kind, 4126);
    CHECK_EQ_U64(test, released->key_code, key_code);
    CHECK_EQ_U64(test, released->pressed, 0);
    CHECK(test, released->delay_us >= 20000u && released->delay_us <= 85000u);
}

static void dstep_check_moves(ctest_t *test, uint32_t start, uint32_t end_pos, const uint32_t target[2]) {
    CHECK(test, end_pos > start);
    for (uint32_t idx = start; idx < end_pos; idx++) {
        CHECK_EQ_U64(test, dstep_kit.drv_trace[idx].kind, 4124);
        CHECK(test, dstep_kit.drv_trace[idx].delay_us >= 4000u && dstep_kit.drv_trace[idx].delay_us <= 18000u);
    }
    CHECK_EQ_U64(test, dstep_kit.drv_trace[end_pos - 1u].pos_x, target[0]);
    CHECK_EQ_U64(test, dstep_kit.drv_trace[end_pos - 1u].pos_y, target[1]);
}

static void dstep_check_button_ev(ctest_t *test, const desk_kit_driver_ev *row, uint8_t pressed) {
    CHECK_EQ_U64(test, row->kind, 4125);
    CHECK_EQ_U64(test, row->button, 1);
    CHECK_EQ_U64(test, row->pressed, pressed);
    CHECK(test, row->delay_us >= 25000u && row->delay_us <= 90000u);
}

static void t_desk_step_move_moves_pointer_and_presses_nothing(ctest_t *test) {
    static const uint32_t target[2] = {400u, 300u};
    work_step step;
    dstep_init(&step, WORK_STEP_MOVE, 400u, 300u);
    CHECK(test, dstep_setup(&step, 1u, 0u) && dstep_start(0u));
    CHECK(test, dstep_finish_step(WORK_STEP_MOVE, 10u));
    CHECK_EQ_U64(test, dstep_kit.drv_trace_overflow, 0);
    CHECK(test, dstep_kit.drv_trace_count >= 2u && dstep_kit.drv_trace_count <= 16u);
    dstep_check_moves(test, 0u, dstep_kit.drv_trace_count, target);
    CHECK_EQ_U64(test, dstep_kit.counts.driver_buttons, 0);
    CHECK_EQ_U64(test, dstep_kit.counts.driver_keys, 0);
    CHECK_EQ_U64(test, dstep_kit.counts.submit_intents, 0);
}

static void t_desk_step_click_moves_then_presses_and_releases_left(ctest_t *test) {
    static const uint32_t target[2] = {500u, 400u};
    work_step step;
    uint32_t total;
    dstep_init(&step, WORK_STEP_CLICK, 500u, 400u);
    CHECK(test, dstep_setup(&step, 1u, 0u) && dstep_start(0u));
    CHECK(test, dstep_finish_step(WORK_STEP_CLICK, 11u));
    total = dstep_kit.drv_trace_count;
    CHECK(test, dstep_kit.drv_trace_overflow == 0u && total >= 3u && total <= 18u);
    dstep_check_moves(test, 0u, total - 2u, target);
    dstep_check_button_ev(test, &dstep_kit.drv_trace[total - 2u], 1u);
    dstep_check_button_ev(test, &dstep_kit.drv_trace[total - 1u], 0u);
    CHECK_EQ_U64(test, dstep_kit.counts.driver_keys, 0);
    CHECK_EQ_U64(test, dstep_kit.counts.submit_intents, 0);
}

static void t_desk_step_type_sends_only_field_keys_with_pacing(ctest_t *test) {
    work_step step;
    static const uint16_t keys[5] = {20u, 9u, 20u, 12u, 5u};
    dstep_init(&step, WORK_STEP_TYPE, 0u, 0u);
    dstep_set_ref(&step, "title");
    CHECK(test, dstep_setup(&step, 1u, 0u) && dstep_start(0u));
    CHECK(test, dstep_finish_step(WORK_STEP_TYPE, 12u));
    CHECK_EQ_U64(test, dstep_kit.drv_trace_count, 10);
    CHECK_EQ_U64(test, dstep_kit.counts.driver_moves, 0);
    CHECK_EQ_U64(test, dstep_kit.counts.driver_buttons, 0);
    for (uint32_t idx = 0u; idx < 5u; idx++) {
        dstep_check_key_pair(test, idx * 2u, keys[idx]);
    }
}

static void t_desk_step_upload_sends_only_media_slot_keys_no_button(ctest_t *test) {
    work_step step;
    static const uint16_t prefix[5] = {9u, 13u, 1u, 7u, 5u};
    dstep_init(&step, WORK_STEP_UPLOAD, 0u, 0u);
    dstep_set_ref(&step, "image_1");
    CHECK(test, dstep_setup(&step, 1u, 0u) && dstep_start(0u));
    CHECK(test, dstep_finish_step(WORK_STEP_UPLOAD, 13u));
    CHECK_EQ_U64(test, dstep_kit.drv_trace_count, 16);
    CHECK_EQ_U64(test, dstep_kit.counts.driver_moves, 0);
    CHECK_EQ_U64(test, dstep_kit.counts.driver_buttons, 0);
    for (uint32_t idx = 0u; idx < 5u; idx++) {
        dstep_check_key_pair(test, idx * 2u, prefix[idx]);
    }
    CHECK_EQ_U64(test, dstep_kit.drv_trace[10].key_code, 70);
    CHECK_EQ_U64(test, dstep_kit.drv_trace[10].pressed, 1);
    dstep_check_key_pair(test, 11u, 37u);
    CHECK_EQ_U64(test, dstep_kit.drv_trace[13].key_code, 70);
    CHECK_EQ_U64(test, dstep_kit.drv_trace[13].pressed, 0);
    dstep_check_key_pair(test, 14u, 28u);
}

static void t_desk_step_key_sends_named_key_down_then_up(ctest_t *test) {
    static const uint16_t allowed[7] = {49u, 50u, 52u, 51u, 55u, 54u, 48u};
    static const uint16_t blocked[2] = {0u, 62u};
    work_step step;
    for (uint32_t idx = 0u; idx < 7u; idx++) {
        dstep_init(&step, WORK_STEP_KEY, 0u, 0u);
        step.key_code = allowed[idx];
        CHECK(test, dstep_setup(&step, 1u, 0u) && dstep_start(0u));
        CHECK(test, dstep_finish_step(WORK_STEP_KEY, 14u));
        CHECK_EQ_U64(test, dstep_kit.drv_trace_count, 2);
        dstep_check_key_pair(test, 0u, allowed[idx]);
        CHECK_EQ_U64(test, dstep_kit.counts.driver_moves, 0);
        CHECK_EQ_U64(test, dstep_kit.counts.driver_buttons, 0);
    }
    for (uint32_t idx = 0u; idx < 2u; idx++) {
        dstep_init(&step, WORK_STEP_KEY, 0u, 0u);
        step.key_code = blocked[idx];
        CHECK(test, dstep_setup(&step, 1u, 0u) && dstep_start(0u));
        CHECK_EQ_U64(test, dstep_kit.drv_trace_count, 0);
        CHECK_EQ_U64(test, dstep_kit.run_ends[0].result, 2);
    }
}

static void t_desk_step_wait_emits_no_driver_input(ctest_t *test) {
    work_step step;
    dstep_init(&step, WORK_STEP_WAIT, 0u, 0u);
    CHECK(test, dstep_setup(&step, 1u, 0u) && dstep_start(0u));
    CHECK(test, dstep_finish_step(WORK_STEP_WAIT, 15u));
    CHECK_EQ_U64(test, dstep_kit.drv_trace_count, 0);
    CHECK_EQ_U64(test, dstep_kit.counts.driver_moves, 0);
    CHECK_EQ_U64(test, dstep_kit.counts.driver_buttons, 0);
    CHECK_EQ_U64(test, dstep_kit.counts.driver_keys, 0);
}

static bool dstep_send_preview(uint32_t run_id, uint16_t step_index) {
    work_preview_fields header = {.run_id = run_id, .step_index = step_index, .field_count = 1u};
    work_field_ref ref = {.field_code = WORK_FIELD_TITLE};
    uint32_t bytes;
    desk_sys_kit_fill(header.frame_hash, WORK_HASH_BYTES, 50u);
    if (!sha256_of("title", 5u, ref.field_hash)) return false;
    bytes = verify_pack_preview(&header, &ref, dstep_pack, sizeof dstep_pack);
    if (bytes == 0u || !desk_sys_kit_step(&dstep_kit, WORK_PREVIEW_FIELDS, dstep_pack, bytes)) return false;
    return desk_sys_kit_answer_preview(&dstep_kit, WORK_VERIFY_YES);
}

static void t_desk_step_submit_only_runs_after_gate_opens(ctest_t *test) {
    dstep_init(&dstep_steps[0], WORK_STEP_TYPE, 0u, 0u);
    dstep_set_ref(&dstep_steps[0], "title");
    dstep_init(&dstep_steps[1], WORK_STEP_MOVE, 920u, 660u);
    dstep_steps[1].flags = WORK_STEP_FLAG_PREVIEW;
    dstep_init(&dstep_steps[2], WORK_STEP_CLICK, 920u, 660u);
    dstep_steps[2].flags = WORK_STEP_FLAG_SUBMIT;
    CHECK(test, dstep_setup(dstep_steps, 3u, 2u) && dstep_start(0u));
    CHECK(test, dstep_finish_step(WORK_STEP_TYPE, 10u));
    CHECK(test, desk_sys_kit_drain_input(&dstep_kit) && dstep_tick(1u));
    CHECK(test, desk_sys_kit_answer_screen(&dstep_kit, 50u));
    CHECK_EQ_U64(test, dstep_kit.counts.driver_buttons, 0);
    CHECK_EQ_U64(test, dstep_kit.counts.submit_intents, 0);
    CHECK(test, dstep_send_preview(1u, 1u));
    CHECK_EQ_U64(test, dstep_kit.counts.gate_opened_count, 1);
    CHECK(test, dstep_finish_step(WORK_STEP_CLICK, 60u));
    CHECK_EQ_U64(test, dstep_kit.counts.submit_intents, 1);
    CHECK_EQ_U64(test, dstep_kit.counts.submit_while_gate_closed, 0);
    CHECK_EQ_U64(test, dstep_kit.counts.driver_buttons, 2);
}

typedef struct dstep_raw_ev {
    uint64_t seq;
    uint32_t len;
    uint16_t kind;
    uint16_t reserved;
    const void *payload;
} dstep_raw_ev;

static void dstep_journal_ev(ctest_t *test, const dstep_raw_ev *item) {
    ev_head head = {.len = item->len, .kind = item->kind, .seq = item->seq, .time_us = INT64_C(1700000000000000)};
    CHECK(test, desk_sys_kit_journal_append(&dstep_kit, &head, item->payload));
}

static void dstep_refold_journal(ctest_t *test) {
    uint32_t offset = 0u;
    evplan_clear_states(&dstep_kit.plan, 0u);
    while (offset < dstep_kit.journal_used) {
        desk_kit_journal_head entry;
        ev_head head = {0};
        uint32_t total;
        memcpy(&entry, dstep_kit.journal + offset, sizeof entry);
        total = DESK_KIT_JHEAD_BYTES + ((entry.len + 7u) & ~7u);
        CHECK(test, total <= dstep_kit.journal_used - offset);
        head.len = entry.len;
        head.kind = entry.kind;
        head.seq = entry.seq;
        head.time_us = entry.time_us;
        evstep_fold(&dstep_kit.plan, 0u, &head, dstep_kit.journal + offset + DESK_KIT_JHEAD_BYTES);
        offset += total;
    }
}

static void dstep_append_old_move_prefix(ctest_t *test) {
    static const work_playbook_loaded hdr = {.wait_budget_ticks = 100u, .step_count = 1u, .gate_step = 0u};
    static const work_run_started rstart = {.run_id = 1u, .step_count = 1u, .site_id = 1u};
    static const work_step_started sact = {.run_id = 1u, .step_index = 0u, .step_kind = WORK_STEP_MOVE,
                                           .phase = WORK_PHASE_ACT, .attempt = 1u};
    static const guest_input_frame_set frame = {.width = 1280u, .height = 800u};
    static const guest_console_unlocked unlock = {{0}};
    uint32_t bytes;
    dstep_init(&dstep_steps[0], WORK_STEP_MOVE, 40u, 30u);
    bytes = run_pack_playbook(&hdr, &dstep_steps[0], dstep_pack, sizeof dstep_pack);
    CHECK(test, bytes > 0u);
    const dstep_raw_ev rows[5] = {
        {1u, sizeof frame, GUEST_INPUT_FRAME_SET, 0u, &frame},
        {2u, sizeof unlock, GUEST_CONSOLE_UNLOCKED, 0u, &unlock},
        {3u, bytes, WORK_PLAYBOOK_LOADED, 0u, dstep_pack},
        {4u, sizeof rstart, WORK_RUN_STARTED, 0u, &rstart},
        {5u, sizeof sact, WORK_STEP_STARTED, 0u, &sact},
    };
    for (uint32_t idx = 0u; idx < 5u; idx++) {
        dstep_journal_ev(test, &rows[idx]);
    }
}

static void dstep_append_old_move_click_tail(ctest_t *test) {
    static const guest_input_click_wanted click = {.pos_x = 40u, .pos_y = 30u, .site_id = 1u, .button = 1u};
    static const guest_input_pointer_move pm1 = {.request_id = 1u, .pos_x = 20u, .pos_y = 15u, .delay_us = 5000u};
    static const guest_input_pointer_move pm2 = {.request_id = 2u, .pos_x = 40u, .pos_y = 30u, .delay_us = 5000u};
    static const guest_input_button bdn = {.request_id = 3u, .delay_us = 30000u, .button = 1u, .pressed = 1u};
    static const guest_input_button bup = {.request_id = 4u, .delay_us = 30000u, .button = 1u, .pressed = 0u};
    static const guest_input_sent sent = {.request_id = 4u};
    static const work_step_ended send = {.run_id = 1u, .step_index = 0u, .result = WORK_STEP_RES_OK};
    static const work_run_ended rend = {.run_id = 1u, .last_step = 0u, .result = WORK_RESULT_DONE};
    const dstep_raw_ev rows[9] = {
        {6u, sizeof click, WORK_GUEST_CLICK_WANTED, 0u, &click},
        {7u, sizeof click, GUEST_INPUT_CLICK_WANTED, 0u, &click},
        {8u, sizeof pm1, GUEST_INPUT_POINTER_MOVE, 0u, &pm1},
        {9u, sizeof pm2, GUEST_INPUT_POINTER_MOVE, 0u, &pm2},
        {10u, sizeof bdn, GUEST_INPUT_BUTTON, 0u, &bdn},
        {11u, sizeof bup, GUEST_INPUT_BUTTON, 0u, &bup},
        {12u, sizeof sent, GUEST_INPUT_SENT, 0u, &sent},
        {13u, sizeof send, WORK_STEP_ENDED, 0u, &send},
        {14u, sizeof rend, WORK_RUN_ENDED, 0u, &rend},
    };
    for (uint32_t idx = 0u; idx < 9u; idx++) {
        dstep_journal_ev(test, &rows[idx]);
    }
}

static void t_desk_step_old_log_move_with_click_folds_equal(ctest_t *test) {
    CHECK(test, desk_sys_kit_open(&dstep_kit));
    dstep_append_old_move_prefix(test);
    dstep_append_old_move_click_tail(test);
    dstep_refold_journal(test);
    CHECK(test, !run_is_active(desk_sys_kit_run(&dstep_kit)));
    CHECK_EQ_U64(test, run_steps_taken(desk_sys_kit_run(&dstep_kit)), 1);
    CHECK_EQ_U64(test, run_last_result(desk_sys_kit_run(&dstep_kit)), 1);
    CHECK_EQ_U64(test, desk_sys_kit_input(&dstep_kit)->active_kind, 0);
    CHECK_EQ_U64(test, desk_sys_kit_input(&dstep_kit)->last_x, 40);
    CHECK_EQ_U64(test, desk_sys_kit_input(&dstep_kit)->last_y, 30);
    CHECK_EQ_U64(test, desk_sys_kit_input(&dstep_kit)->actions_in_run, 1);
    CHECK_EQ_U64(test, desk_sys_kit_input(&dstep_kit)->last_request_id, 4);
    CHECK(test, !guest_gate_is_locked(desk_sys_kit_gate(&dstep_kit)));
}

static void dstep_fill_random_step(work_step *step, uint64_t *rng, bool allow_click) {
    static const uint8_t no_btn[5] = {WORK_STEP_MOVE, WORK_STEP_TYPE, WORK_STEP_UPLOAD, WORK_STEP_KEY, WORK_STEP_WAIT};
    static const uint8_t keys[7] = {49u, 50u, 52u, 51u, 55u, 54u, 48u};
    uint8_t kind = allow_click ? (uint8_t)(1u + (dstep_rng_next(rng) % 6u)) : no_btn[dstep_rng_next(rng) % 5u];
    uint32_t pos_x = (uint32_t)(dstep_rng_next(rng) % 1280u);
    uint32_t pos_y = (uint32_t)(dstep_rng_next(rng) % 800u);
    dstep_init(step, kind, pos_x, pos_y);
    if (kind == WORK_STEP_TYPE) dstep_set_ref(step, "title");
    if (kind == WORK_STEP_UPLOAD) dstep_set_ref(step, "image_1");
    if (kind == WORK_STEP_KEY) step->key_code = keys[dstep_rng_next(rng) % 7u];
}

static uint32_t dstep_check_step_buttons(ctest_t *test, uint32_t start, uint32_t end_pos, uint8_t kind) {
    uint32_t downs = 0u;
    uint32_t idx = start;
    while (idx < end_pos) {
        if (dstep_kit.drv_trace[idx].kind == 4125u) {
            CHECK_EQ_U64(test, dstep_kit.drv_trace[idx].button, 1);
            CHECK_EQ_U64(test, dstep_kit.drv_trace[idx].pressed, 1);
            CHECK(test, idx + 1u < end_pos);
            CHECK_EQ_U64(test, dstep_kit.drv_trace[idx + 1u].kind, 4125);
            CHECK_EQ_U64(test, dstep_kit.drv_trace[idx + 1u].button, 1);
            CHECK_EQ_U64(test, dstep_kit.drv_trace[idx + 1u].pressed, 0);
            downs += 1u;
            idx += 2u;
        } else {
            idx += 1u;
        }
    }
    CHECK_EQ_U64(test, downs, kind == WORK_STEP_CLICK ? 1u : 0u);
    return downs;
}

static void dstep_run_prop_trial(ctest_t *test, uint64_t *rng, bool allow_click) {
    uint16_t count = (uint16_t)(1u + (dstep_rng_next(rng) % DSTEP_PROP_STEPS));
    uint32_t clicks = 0u;
    uint32_t downs = 0u;
    for (uint16_t idx = 0u; idx < count; idx++) {
        dstep_fill_random_step(&dstep_steps[idx], rng, allow_click);
    }
    CHECK(test, dstep_setup(dstep_steps, count, (uint16_t)(count - 1u)) && dstep_start(0u));
    for (uint16_t idx = 0u; idx < count; idx++) {
        uint32_t start = dstep_kit.drv_trace_count;
        CHECK(test, dstep_finish_step(dstep_steps[idx].kind, (uint8_t)(20u + idx)));
        CHECK_EQ_U64(test, dstep_kit.drv_trace_overflow, 0);
        if (dstep_steps[idx].kind == WORK_STEP_CLICK) clicks += 1u;
        downs += dstep_check_step_buttons(test, start, dstep_kit.drv_trace_count, dstep_steps[idx].kind);
    }
    CHECK_EQ_U64(test, downs, allow_click ? clicks : 0u);
    if (!allow_click) CHECK_EQ_U64(test, dstep_kit.counts.driver_buttons, 0);
}

static void t_desk_steps_property_button_entries_match_click_steps(ctest_t *test) {
    uint64_t rng = UINT64_C(0xC0FFEE515E000001);
    for (uint32_t trial = 0u; trial < DSTEP_PROP_TRIALS; trial++) {
        dstep_run_prop_trial(test, &rng, false);
    }
    for (uint32_t trial = 0u; trial < DSTEP_PROP_TRIALS; trial++) {
        dstep_run_prop_trial(test, &rng, true);
    }
}

CTEST_SUITE("desk_steps",
            {"desk_step_move_moves_pointer_and_presses_nothing",
             t_desk_step_move_moves_pointer_and_presses_nothing},
            {"desk_step_click_moves_then_presses_and_releases_left",
             t_desk_step_click_moves_then_presses_and_releases_left},
            {"desk_step_type_sends_only_field_keys_with_pacing",
             t_desk_step_type_sends_only_field_keys_with_pacing},
            {"desk_step_upload_sends_only_media_slot_keys_no_button",
             t_desk_step_upload_sends_only_media_slot_keys_no_button},
            {"desk_step_key_sends_named_key_down_then_up",
             t_desk_step_key_sends_named_key_down_then_up},
            {"desk_step_wait_emits_no_driver_input",
             t_desk_step_wait_emits_no_driver_input},
            {"desk_step_submit_only_runs_after_gate_opens",
             t_desk_step_submit_only_runs_after_gate_opens},
            {"desk_step_old_log_move_with_click_folds_equal",
             t_desk_step_old_log_move_with_click_folds_equal},
            {"desk_steps_property_button_entries_match_click_steps",
             t_desk_steps_property_button_entries_match_click_steps})
