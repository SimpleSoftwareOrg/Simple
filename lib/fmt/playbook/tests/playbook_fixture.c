#include <string.h>

#include "lib/fmt/playbook/tests/playbook_fixture.h"

const char playbook_example_text[] =
    "playbook local_form_create 1 1280 800\n"
    "host form.test.example\n"
    "precond session_alive\n"
    "precond console_unlocked\n"
    "precond media_staged\n"
    "precond host_allowed\n"
    "landmark signed_in_home\n"
    "control title_input 240,180,640,40 "
    "1111111111111111111111111111111111111111111111111111111111111111:3 locate_control Title\n"
    "control date_input 240,260,320,40 "
    "2222222222222222222222222222222222222222222222222222222222222222:3 locate_control Date\n"
    "control body_input 240,340,640,160 "
    "3333333333333333333333333333333333333333333333333333333333333333:3 locate_control Description\n"
    "control upload_btn 240,540,180,40 "
    "4444444444444444444444444444444444444444444444444444444444444444:3 locate_control Add image\n"
    "control preview_btn 720,660,160,44 "
    "5555555555555555555555555555555555555555555555555555555555555555:3 locate_control Preview\n"
    "control submit_btn 920,660,160,44 "
    "6666666666666666666666666666666666666666666666666666666666666666:3 locate_control Publish\n"
    "screen signed_in_home\n"
    "check signed_in_home hash 0,0,1280,64 "
    "7777777777777777777777777777777777777777777777777777777777777777\n"
    "check signed_in_home model 0,0,1280,800 session_alive\n"
    "screen title_focused\n"
    "check title_focused model 220,160,680,80 screen_matches\n"
    "screen title_filled\n"
    "check title_filled model 220,160,680,80 screen_matches\n"
    "screen date_focused\n"
    "check date_focused model 220,240,360,80 screen_matches\n"
    "screen date_filled\n"
    "check date_filled model 220,240,360,80 screen_matches\n"
    "screen body_focused\n"
    "check body_focused model 220,320,680,200 screen_matches\n"
    "screen body_filled\n"
    "check body_filled model 220,320,680,200 screen_matches\n"
    "screen file_dialog_open\n"
    "check file_dialog_open model 160,100,960,600 screen_matches\n"
    "screen image_attached\n"
    "check image_attached crop 240,540,260,80 "
    "8888888888888888888888888888888888888888888888888888888888888888 5\n"
    "check image_attached model 220,520,320,120 screen_matches\n"
    "screen preview_shown\n"
    "check preview_shown crop 160,120,960,520 "
    "9999999999999999999999999999999999999999999999999999999999999999 4\n"
    "check preview_shown model 160,120,960,520 screen_matches\n"
    "screen post_published\n"
    "check post_published hash 0,0,1280,64 "
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n"
    "check post_published model 160,120,960,480 screen_matches\n"
    "step 1 move title_input signed_in_home 2000\n"
    "step 2 click title_input title_focused 2000\n"
    "step 3 type title title_filled 5000\n"
    "step 4 move date_input title_filled 2000\n"
    "step 5 click date_input date_focused 2000\n"
    "step 6 type event_date date_filled 4000\n"
    "step 7 move body_input date_filled 2000\n"
    "step 8 click body_input body_focused 2000\n"
    "step 9 type body_text body_filled 10000\n"
    "step 10 move upload_btn body_filled 2000\n"
    "step 11 click upload_btn file_dialog_open 3000\n"
    "step 12 upload image_1 file_dialog_open 5000\n"
    "step 13 key Enter image_attached 8000\n"
    "step 14 move preview_btn image_attached 2000\n"
    "step 15 click preview_btn preview_shown 8000\n"
    "step 16 move submit_btn preview_shown 2000\n"
    "step 17 click submit_btn post_published 10000\n"
    "preview 160,120,960,520 preview_matches title,event_date,body_text,image_1\n"
    "gate 17 submit_btn submit_ready\n"
    "readback post_published readback_outcome 15000\n";

const size_t playbook_example_len = sizeof playbook_example_text - 1u;

const char playbook_minimal_text[] =
    "playbook min_site 1 1280 800\n"
    "host site.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control send_btn 10,20,100,40 none none Send\n"
    "screen home_screen\n"
    "check home_screen model 0,0,1280,800 session_alive\n"
    "step 1 move send_btn home_screen 1000\n"
    "step 2 click send_btn home_screen 1000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 2 send_btn submit_ready\n"
    "readback home_screen readback_outcome 1000\n";

const size_t playbook_minimal_len = sizeof playbook_minimal_text - 1u;

const char playbook_delta_text[] =
    "playbook delta_site 1 1280 800\n"
    "host site.test.example\n"
    "precond session_alive\n"
    "landmark home_screen\n"
    "control send_btn 10,20,100,40 "
    "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb:3:255 none Send\n"
    "screen home_screen\n"
    "check home_screen crop 0,0,1280,800 "
    "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb 5 1\n"
    "step 1 move send_btn home_screen 1000\n"
    "step 2 click send_btn home_screen 1000\n"
    "preview 0,0,1280,800 preview_matches title\n"
    "gate 2 send_btn submit_ready\n"
    "readback home_screen readback_outcome 1000\n";

const size_t playbook_delta_len = sizeof playbook_delta_text - 1u;

static bool rect_eq(playbook_rect_t left, playbook_rect_t right) {
    return left.pos_x == right.pos_x && left.pos_y == right.pos_y && left.width == right.width &&
           left.height == right.height;
}

static bool one_control_eq(const playbook_control_t *lhs, const playbook_control_t *rhs) {
    if (lhs->name_len != rhs->name_len || lhs->label_len != rhs->label_len || lhs->has_crop != rhs->has_crop) {
        return false;
    }
    if (lhs->crop_tol != rhs->crop_tol || lhs->crop_delta != rhs->crop_delta ||
        lhs->fallback_qid != rhs->fallback_qid || !rect_eq(lhs->region, rhs->region)) {
        return false;
    }
    return memcmp(lhs->name, rhs->name, lhs->name_len) == 0 &&
           memcmp(lhs->label, rhs->label, lhs->label_len) == 0 &&
           memcmp(lhs->crop_hash, rhs->crop_hash, PLAYBOOK_HASH_BYTES) == 0;
}

static bool controls_eq(const playbook_t *left, const playbook_t *right) {
    if (left->control_count != right->control_count) {
        return false;
    }
    for (uint8_t idx = 0; idx < left->control_count; idx++) {
        if (!one_control_eq(&left->controls[idx], &right->controls[idx])) {
            return false;
        }
    }
    return true;
}

static bool one_check_eq(const playbook_check_t *lck, const playbook_check_t *rck) {
    if (lck->present != rck->present || lck->kind != rck->kind || lck->crop_tol != rck->crop_tol) {
        return false;
    }
    if (lck->crop_delta != rck->crop_delta) {
        return false;
    }
    return lck->qid == rck->qid && rect_eq(lck->region, rck->region) &&
           memcmp(lck->hash, rck->hash, PLAYBOOK_HASH_BYTES) == 0;
}

static bool one_screen_eq(const playbook_screen_t *lhs, const playbook_screen_t *rhs) {
    if (lhs->name_len != rhs->name_len || lhs->check_count != rhs->check_count ||
        memcmp(lhs->name, rhs->name, lhs->name_len) != 0) {
        return false;
    }
    for (uint8_t kind = 0; kind < PLAYBOOK_CHECKS_MAX; kind++) {
        if (!one_check_eq(&lhs->checks[kind], &rhs->checks[kind])) {
            return false;
        }
    }
    return true;
}

static bool screens_eq(const playbook_t *left, const playbook_t *right) {
    if (left->screen_count != right->screen_count) {
        return false;
    }
    for (uint8_t idx = 0; idx < left->screen_count; idx++) {
        if (!one_screen_eq(&left->screens[idx], &right->screens[idx])) {
            return false;
        }
    }
    return true;
}

static bool steps_eq(const playbook_t *left, const playbook_t *right) {
    if (left->step_count != right->step_count) {
        return false;
    }
    for (uint8_t idx = 0; idx < left->step_count; idx++) {
        const playbook_step_t *lst = &left->steps[idx];
        const playbook_step_t *rst = &right->steps[idx];
        if (lst->seq != rst->seq || lst->kind != rst->kind || lst->arg_index != rst->arg_index) {
            return false;
        }
        if (lst->screen_index != rst->screen_index || lst->wait_ms != rst->wait_ms) {
            return false;
        }
    }
    return true;
}

static bool preview_gate_eq(const playbook_t *left, const playbook_t *right) {
    if (!rect_eq(left->preview.region, right->preview.region) || left->preview.qid != right->preview.qid ||
        left->preview.field_count != right->preview.field_count) {
        return false;
    }
    if (memcmp(left->preview.fields, right->preview.fields, left->preview.field_count) != 0) {
        return false;
    }
    return left->gate.step_seq == right->gate.step_seq && left->gate.control_index == right->gate.control_index &&
           left->gate.qid == right->gate.qid;
}

static bool tail_eq(const playbook_t *left, const playbook_t *right) {
    if (left->readback_count != right->readback_count || !steps_eq(left, right) || !preview_gate_eq(left, right)) {
        return false;
    }
    for (uint8_t idx = 0; idx < left->readback_count; idx++) {
        const playbook_readback_t *lrb = &left->readbacks[idx];
        const playbook_readback_t *rrb = &right->readbacks[idx];
        if (lrb->screen_index != rrb->screen_index || lrb->qid != rrb->qid || lrb->wait_ms != rrb->wait_ms) {
            return false;
        }
    }
    return true;
}

static bool head_eq(const playbook_t *left, const playbook_t *right) {
    if (left->format_ver != right->format_ver || left->total_wait_ms != right->total_wait_ms ||
        left->frame_width != right->frame_width || left->frame_height != right->frame_height) {
        return false;
    }
    if (left->name_len != right->name_len || left->landmark_screen != right->landmark_screen ||
        left->host_count != right->host_count || left->precond_count != right->precond_count) {
        return false;
    }
    return memcmp(left->name, right->name, left->name_len) == 0 &&
           memcmp(left->preconds, right->preconds, left->precond_count) == 0;
}

bool playbook_test_equal(const playbook_t *left, const playbook_t *right) {
    if (!head_eq(left, right)) {
        return false;
    }
    for (uint8_t idx = 0; idx < left->host_count; idx++) {
        if (left->hosts[idx].len != right->hosts[idx].len ||
            memcmp(left->hosts[idx].name, right->hosts[idx].name, left->hosts[idx].len) != 0) {
            return false;
        }
    }
    return controls_eq(left, right) && screens_eq(left, right) && tail_eq(left, right);
}

void playbook_put_line(core_buf_t *out, const char *line) {
    core_buf_put_str(out, core_str_from_cstr(line));
    core_buf_put_char(out, '\n');
}

void playbook_put_rep(core_buf_t *out, char chr, size_t count) {
    for (size_t idx = 0; idx < count; idx++) {
        core_buf_put_char(out, chr);
    }
}

void playbook_put_min_head(core_buf_t *out) {
    playbook_put_line(out, "playbook min_site 1 1280 800");
    playbook_put_line(out, "host site.test.example");
    playbook_put_line(out, "precond session_alive");
    playbook_put_line(out, "landmark home_screen");
    playbook_put_line(out, "control send_btn 10,20,100,40 none none Send");
    playbook_put_line(out, "screen home_screen");
    playbook_put_line(out, "check home_screen model 0,0,1280,800 session_alive");
}

void playbook_put_min_tail(core_buf_t *out) {
    playbook_put_line(out, "step 1 move send_btn home_screen 1000");
    playbook_put_line(out, "step 2 click send_btn home_screen 1000");
    playbook_put_line(out, "preview 0,0,1280,800 preview_matches title");
    playbook_put_line(out, "gate 2 send_btn submit_ready");
    playbook_put_line(out, "readback home_screen readback_outcome 1000");
}
