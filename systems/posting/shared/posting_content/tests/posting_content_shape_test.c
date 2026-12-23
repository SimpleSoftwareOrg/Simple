#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_content_shape/posting_content_shape.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/posting_content.h"

static posting_content_state state;
static char title_buf[128];
static char text_buf[2048];
static post_image_choice image_choices[4];
static post_event event_work;
static post_limits limits_work;
static posting_content_shape_out shape_out;
static unsigned char ev_buf[512];

static void fold_ev(uint16_t kind, const void *payload, uint32_t len) {
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = 1800000000000000LL};
    const ev_selector *sel = &posting_content_module.selectors[0];
    for (uint16_t idx = 0; idx < sel->fold_count; idx++) {
        if (sel->folds[idx].kind == kind) {
            sel->folds[idx].fold(&state, &head, payload);
            return;
        }
    }
}

static void make_id(uint8_t out[16], uint8_t tag, uint8_t num) {
    memset(out, 0, 16);
    out[0] = tag;
    out[15] = num;
}

static void seed_post_and_due(void) {
    editorial_post_drafted draft;
    editorial_pub_due due;
    memset(&draft, 0, sizeof draft);
    make_id(draft.post_id, 0x11, 1);
    make_id(draft.event_id, 0x22, 1);
    draft.revision = 1;
    draft.channel = 3;
    draft.text_bytes = 5;
    draft.lang[0] = 'e';
    draft.lang[1] = 'n';
    draft.origin = 1;
    memcpy(ev_buf, &draft, sizeof draft);
    memcpy(ev_buf + sizeof draft, "Hello", 5);
    fold_ev(EDITORIAL_POST_DRAFTED, ev_buf, (uint32_t)sizeof draft + 5);
    memset(&due, 0, sizeof due);
    make_id(due.pub_id, 0x33, 1);
    make_id(due.post_id, 0x11, 1);
    due.revision = 1;
    due.channel = 3;
    due.mode = 1;
    fold_ev(EDITORIAL_PUB_DUE, &due, sizeof due);
}

static void seed_channel_and_event(void) {
    editorial_channel_desc desc;
    calendar_event_set core;
    calendar_put_name name;
    memset(&desc, 0, sizeof desc);
    desc.text_max_chars = 1500;
    desc.title_max_chars = 58;
    desc.channel = 3;
    desc.mode = 1;
    desc.enabled = 1;
    desc.lang_count = 1;
    desc.name_bytes = 3;
    memcpy(ev_buf, &desc, sizeof desc);
    memcpy(ev_buf + sizeof desc, "gbp", 3);
    fold_ev(EDITORIAL_CHANNEL_DESC, ev_buf, (uint32_t)sizeof desc + 3);
    memset(&core, 0, sizeof core);
    make_id(core.event_id, 0x22, 1);
    core.start_utc = 1778886000;
    core.end_utc = 1778900400;
    core.brand = 1;
    core.status = 1;
    fold_ev(POSTING_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core);
    memset(&name, 0, sizeof name);
    make_id(name.event_id, 0x22, 1);
    name.text_bytes = 13;
    memcpy(ev_buf, &name, sizeof name);
    memcpy(ev_buf + sizeof name, "Night Session", 13);
    fold_ev(POSTING_FOREIGN_CALENDAR_EVENT_NAMED, ev_buf, (uint32_t)sizeof name + 13);
}

static void t_shape_calls_lib_fmt_post_for_title_and_text(ctest_t *test) {
    uint8_t pub_id[16];
    posting_content_shape_req req = {.text_buf = text_buf, .text_cap = sizeof text_buf,
                                     .title_buf = title_buf, .title_cap = sizeof title_buf,
                                     .images = image_choices, .images_cap = 4,
                                     .event_work = &event_work, .limits_work = &limits_work};
    memset(&state, 0, sizeof state);
    seed_post_and_due();
    seed_channel_and_event();
    make_id(pub_id, 0x33, 1);
    CHECK(test, posting_content_shape(&state, pub_id, &req, &shape_out));
    CHECK_EQ_U64(test, shape_out.has_title, 1);
    CHECK_EQ_U64(test, shape_out.title_result.status, POST_OK);
    CHECK(test, shape_out.title_result.length > 13);
    CHECK(test, shape_out.title_result.length <= 58);
    CHECK_EQ_U64(test, shape_out.has_text, 1);
    CHECK_EQ_U64(test, shape_out.text_result.status, POST_OK);
    CHECK(test, shape_out.text_result.length > 0);
}

CTEST_SUITE("posting_content_shape",
            {"shape_calls_lib_fmt_post_for_title_and_text",
             t_shape_calls_lib_fmt_post_for_title_and_text})
