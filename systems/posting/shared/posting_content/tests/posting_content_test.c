#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posts_checks/posts_checks.h"
#include "systems/posting/foreign/posting_foreign.h"
#include "systems/posting/shared/posting_content/tests/posting_content_kit.h"
#include "systems/posting/shared/posting_content_desk/posting_content_desk.h"

static posting_content_state state;
static posting_content_view view;
static unsigned char ev_buf[1024];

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

static void push_rule(void) {
    editorial_route_set rule = {.route_id = 9, .channel = 1, .kind_mask = 15, .enabled = 1, .lang = {'e', 'n'}};
    fold_ev(EDITORIAL_ROUTE_SET, &rule, sizeof rule);
}

static int64_t event_start_of(const uint8_t event_id[16]) {
    (void)posting_content_kit_event(&state, event_id, 1800127800);
    for (uint32_t slot = 0; slot < POSTING_CONTENT_EVENTS_CAP; slot++) {
        const posting_content_event *event = &state.events[slot];
        if (event->used != 0 && memcmp(event->event_id, event_id, 16) == 0) return event->start_utc;
    }
    return 0;
}

static void approval_hash_of(const uint8_t post_id[16], uint8_t out[32]) {
    static posting_content_approval found;
    memset(out, 0, 32);
    if (posting_content_approval_of(&state, post_id, &found)) memcpy(out, found.hash, 32);
}

static void push_draft_event(const char *text, const char *variant, uint8_t img_count) {
    editorial_post_drafted draft;
    uint16_t tlen = (uint16_t)strlen(text);
    memset(&draft, 0, sizeof draft);
    make_id(draft.post_id, 0x10, 1);
    make_id(draft.event_id, 0x20, 1);
    draft.event_start_utc = event_start_of(draft.event_id);
    draft.revision = 1;
    draft.text_bytes = tlen;
    draft.channel = 1;
    draft.brand = 1;
    draft.image_count = img_count;
    draft.lang[0] = 'e';
    draft.lang[1] = 'n';
    draft.origin = 1;
    if (img_count > 0) memcpy(draft.images, variant, strlen(variant));
    memcpy(ev_buf, &draft, sizeof draft);
    memcpy(ev_buf + sizeof draft, text, tlen);
    fold_ev(EDITORIAL_POST_DRAFTED, ev_buf, (uint32_t)sizeof draft + tlen);
}

static void push_draft_approve_due(const char *text, const char *variant, uint8_t img_count,
                                   bool bad_hash) {
    editorial_post_approved appr;
    editorial_pub_due due;
    push_draft_event(text, variant, img_count);
    memset(&appr, 0, sizeof appr);
    make_id(appr.post_id, 0x10, 1);
    appr.revision = 1;
    appr.person = 7;
    approval_hash_of(appr.post_id, appr.content_hash);
    if (bad_hash) appr.content_hash[0] ^= 0xFFu;
    fold_ev(EDITORIAL_POST_APPROVED, &appr, sizeof appr);
    memset(&due, 0, sizeof due);
    make_id(due.pub_id, 0x30, 1);
    make_id(due.post_id, 0x10, 1);
    due.revision = 1;
    due.channel = 1;
    due.mode = 1;
    fold_ev(EDITORIAL_PUB_DUE, &due, sizeof due);
}

static void push_event_core_and_name(const char *title, int64_t start_utc, int64_t end_utc) {
    calendar_event_set core;
    unsigned char nbuf[sizeof(calendar_put_name) + 64];
    calendar_put_name name;
    memset(&core, 0, sizeof core);
    make_id(core.event_id, 0x20, 1);
    core.start_utc = start_utc;
    core.end_utc = end_utc;
    core.brand = 1;
    core.status = 1;
    fold_ev(POSTING_FOREIGN_CALENDAR_EVENT_SET, &core, sizeof core);
    memset(&name, 0, sizeof name);
    make_id(name.event_id, 0x20, 1);
    name.text_bytes = (uint16_t)strlen(title);
    memcpy(nbuf, &name, sizeof name);
    memcpy(nbuf + sizeof name, title, name.text_bytes);
    fold_ev(POSTING_FOREIGN_CALENDAR_EVENT_NAMED, nbuf, (uint32_t)sizeof name + name.text_bytes);
}

typedef struct test_event_spec {
    const char *title;
    const char *variant;
    const char *url;
    int64_t start_utc;
    int64_t end_utc;
} test_event_spec;

static void push_event_and_image(const test_event_spec *spec) {
    calendar_event_images_set iset;
    calendar_image_row row;
    push_event_core_and_name(spec->title, spec->start_utc, spec->end_utc);
    memset(&iset, 0, sizeof iset);
    memset(&row, 0, sizeof row);
    make_id(iset.event_id, 0x20, 1);
    iset.count = 1;
    row.var_len = (uint8_t)strlen(spec->variant);
    row.url_len = (uint16_t)strlen(spec->url);
    memcpy(row.variant, spec->variant, row.var_len);
    memcpy(row.url, spec->url, row.url_len);
    memcpy(ev_buf, &iset, sizeof iset);
    memcpy(ev_buf + sizeof iset, &row, sizeof row);
    fold_ev(POSTING_FOREIGN_CALENDAR_EVENT_IMAGES_SET, ev_buf, sizeof iset + sizeof row);
}

static void push_image_base(const char *base) {
    unsigned char buf[sizeof(editorial_image_base_set) + 256];
    editorial_image_base_set item = {.base_bytes = (uint16_t)strlen(base)};
    memcpy(buf, &item, sizeof item);
    if (item.base_bytes > 0) memcpy(buf + sizeof item, base, item.base_bytes);
    fold_ev(EDITORIAL_IMAGE_BASE_SET, buf, (uint32_t)sizeof item + item.base_bytes);
}

static void push_route_ids(uint16_t route_id, uint8_t channel, uint8_t kind, const char *val) {
    unsigned char buf[sizeof(editorial_route_ids_set) + 64];
    editorial_route_ids_set item = {.route_id = route_id, .channel = channel, .id_count = 1,
                                    .kinds = {kind, 0, 0, 0}, .len_0 = (uint8_t)strlen(val)};
    memcpy(buf, &item, sizeof item);
    memcpy(buf + sizeof item, val, item.len_0);
    fold_ev(EDITORIAL_ROUTE_IDS_SET, buf, (uint32_t)sizeof item + item.len_0);
}

static void push_route_story(uint16_t route_id, uint8_t channel, uint8_t story) {
    editorial_route_story_set item = {.route_id = route_id, .channel = channel, .story = story};
    fold_ev(EDITORIAL_ROUTE_STORY_SET, &item, sizeof item);
}

static void posting_content_story_setup(uint8_t pub_id[16], uint8_t post_id[16]) {
    editorial_route_set route = {.route_id = 1, .channel = 1, .brand = 1, .kind_mask = 1,
                                 .enabled = 1, .lang = {'e', 'n'}};
    memset(&state, 0, sizeof state);
    make_id(pub_id, 0x30, 1);
    push_draft_approve_due("Story body", "portrait", 1, false);
    memcpy(post_id, state.posts[0].post_id, 16);
    fold_ev(EDITORIAL_ROUTE_SET, &route, sizeof route);
}

static void t_story_setting_resolves_route_then_channel(ctest_t *test) {
    uint8_t pub_id[16], post_id[16];
    posting_content_story_setup(pub_id, post_id);
    CHECK(test, posting_content_lookup(&state, pub_id, &view));
    CHECK_EQ_U64(test, view.story, 0);
    push_route_story(1, 1, 1);
    CHECK(test, posting_content_lookup(&state, pub_id, &view));
    CHECK_EQ_U64(test, view.story, 1);
    CHECK_EQ_U64(test, posting_content_route_story_of(&state, 1, 1), 1);
    CHECK_EQ_U64(test, posting_content_post_story_of(&state, post_id, 1), 1);
    push_route_story(0, 1, 1);
    CHECK(test, posting_content_lookup(&state, pub_id, &view));
    CHECK_EQ_U64(test, view.story, 1);
}

static void t_post_story_lookup_uses_route_and_channel_defaults(ctest_t *test) {
    uint8_t pub_id[16], post_id[16];
    posting_content_story_setup(pub_id, post_id);
    push_route_story(0, 1, 1);
    CHECK_EQ_U64(test, posting_content_post_story_of(&state, post_id, 1), 1);
    push_route_story(1, 1, 0);
    CHECK_EQ_U64(test, posting_content_post_story_of(&state, post_id, 1), 0);
    CHECK_EQ_U64(test, posting_content_route_story_of(&state, 1, 1), 0);
    push_route_story(0, 1, 0);
    CHECK_EQ_U64(test, posting_content_post_story_of(&state, post_id, 1), 0);
    CHECK_EQ_U64(test, posting_content_post_story_of(&state, post_id, 17), 0);
    CHECK_EQ_U64(test, posting_content_post_story_of(NULL, post_id, 1), 0);
}

static void t_story_setting_rejects_invalid_and_ignores_bad_lookup(ctest_t *test) {
    editorial_route_story_set bad[4] = {
        {.route_id = 65, .channel = 1, .story = 1},
        {.route_id = 1, .channel = 0, .story = 1},
        {.route_id = 1, .channel = 1, .story = 2},
        {.route_id = 1, .channel = 1, .story = 1, .reserved = {1}}
    };
    memset(&state, 0, sizeof state);
    for (size_t idx = 0; idx < 4; idx++) fold_ev(EDITORIAL_ROUTE_STORY_SET, &bad[idx], sizeof bad[idx]);
    CHECK_EQ_U64(test, posting_content_counts_of(&state).unapplied, 4);
    CHECK_EQ_U64(test, posting_content_route_story_of(&state, 1, 1), 0);
    CHECK_EQ_U64(test, posting_content_route_story_of(NULL, 1, 1), 0);
    CHECK_EQ_U64(test, posting_content_route_story_of(&state, 1, 0), 0);
    CHECK_EQ_U64(test, posting_content_route_story_of(&state, 1, 17), 0);
}

static void t_lookup_requires_image_base(ctest_t *test) {
    uint8_t pub_id[16];
    const char *url = "https://media.club.example/events/poster.jpg";
    test_event_spec spec = {.title = "Night One", .variant = "portrait", .url = url,
                            .start_utc = 1811282400, .end_utc = 1811296800};
    memset(&state, 0, sizeof state);
    make_id(pub_id, 0x30, 1);
    push_rule();
    push_event_and_image(&spec);
    push_route_ids(0, 1, 1, "@club_channel");
    push_draft_approve_due("Live tonight", "portrait", 1, false);
    CHECK(test, posting_content_lookup(&state, pub_id, &view));
    CHECK_EQ_U64(test, view.approved, 1);
    CHECK_EQ_U64(test, view.story, 0);
    CHECK_EQ_U64(test, view.has_image_base, 0);
    CHECK_EQ_U64(test, view.images[0].has_url, 0);
    CHECK_EQ_STR(test, view.text.ptr, "Live tonight");
    CHECK_EQ_U64(test, view.has_event_time, 1);
    CHECK_EQ_U64(test, view.has_offsets, 0);
    CHECK_EQ_U64(test, posting_content_find_route_id(&view, 1).len, 13);
    push_image_base("https://media.club.example/events");
    CHECK(test, posting_content_lookup(&state, pub_id, &view));
    CHECK_EQ_U64(test, view.has_image_base, 1);
    CHECK_EQ_U64(test, view.images[0].has_url, 1);
    CHECK_EQ_MEM(test, view.images[0].url, view.images[0].url_len, url, strlen(url));
}

static void t_tampered_approval_hash_marks_unapproved(ctest_t *test) {
    uint8_t pub_id[16];
    memset(&state, 0, sizeof state);
    make_id(pub_id, 0x30, 1);
    push_draft_approve_due("Tampered", "portrait", 0, true);
    CHECK(test, posting_content_lookup(&state, pub_id, &view));
    CHECK_EQ_U64(test, view.approved, 0);
}

static void t_zone_offsets_follow_dst_and_route_slot_overrides_default(ctest_t *test) {
    uint8_t pub_id[16];
    editorial_rule_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 10800,
                                    .dst_start_month = 3, .dst_start_hour_utc = 1,
                                    .dst_end_month = 10, .dst_end_hour_utc = 1};
    editorial_route_set route = {.route_id = 3, .channel = 1, .brand = 1, .kind_mask = 1,
                                 .enabled = 1, .lang = {'e', 'n'}};
    memset(&state, 0, sizeof state);
    make_id(pub_id, 0x30, 1);
    push_draft_approve_due("Summer event", "portrait", 0, false);
    test_event_spec spec = {.title = "Summer", .variant = "portrait",
                            .url = "https://media.club.example/a.jpg",
                            .start_utc = 1782864000, .end_utc = 1798675200};
    push_event_and_image(&spec);
    fold_ev(EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone);
    fold_ev(EDITORIAL_ROUTE_SET, &route, sizeof route);
    push_route_ids(0, 1, 1, "@default");
    push_route_ids(3, 1, 1, "@route_three");
    CHECK(test, posting_content_lookup(&state, pub_id, &view));
    CHECK_EQ_U64(test, view.has_offsets, 1);
    CHECK_EQ_I64(test, view.start_offset_s, 10800);
    CHECK_EQ_I64(test, view.end_offset_s, 7200);
    CHECK_EQ_I64(test, view.sent_start_utc, 1800127800);
    CHECK_EQ_I64(test, view.sent_offset_s, 7200);
    CHECK_EQ_MEM(test, posting_content_find_route_id(&view, 1).ptr, 12, "@route_three", 12);
    CHECK_EQ_U64(test, view.event_title.len, 6);
}

static void t_missing_image_base_prefix_boundary_and_clear(ctest_t *test) {
    uint8_t pub_id[16];
    memset(&state, 0, sizeof state);
    make_id(pub_id, 0x30, 1);
    push_draft_approve_due("Boundary", "portrait", 1, false);
    test_event_spec spec = {.title = "Bound", .variant = "portrait",
                            .url = "https://media.club.example.evil/poster.jpg",
                            .start_utc = 1800000000, .end_utc = 1800003600};
    push_event_and_image(&spec);
    push_image_base("https://media.club.example");
    CHECK(test, posting_content_lookup(&state, pub_id, &view));
    CHECK_EQ_U64(test, view.images[0].has_url, 0);
    push_image_base("");
    CHECK(test, posting_content_lookup(&state, pub_id, &view));
    CHECK_EQ_U64(test, view.has_image_base, 0);
    CHECK_EQ_U64(test, posting_content_counts_of(&state).unapplied, 0);
}

static void compute_v2_hash(const char *text, const char *variant, const char *url, uint8_t out[32]) {
    char images[EDITORIAL_IMAGES_BYTES] = {0};
    core_str_t urls[EDITORIAL_IMAGES_MAX] = {{NULL, 0}};
    posts_content_ref content = {.text = text, .text_bytes = (uint16_t)strlen(text), .image_count = 1,
                                 .images = images, .image_urls = urls, .lang = {'e', 'n'}};
    memcpy(images, variant, strlen(variant));
    urls[0] = core_str_from_cstr(url);
    (void)posts_content_hash(&content, out);
}

static void push_pictured_approve_due(const char *text, const char *variant, const char *old_form_url) {
    editorial_post_approved appr;
    editorial_pub_due due;
    push_draft_event(text, variant, 1);
    memset(&appr, 0, sizeof appr);
    make_id(appr.post_id, 0x10, 1);
    appr.revision = 1;
    appr.person = 7;
    if (old_form_url != NULL) compute_v2_hash(text, variant, old_form_url, appr.content_hash);
    else approval_hash_of(appr.post_id, appr.content_hash);
    fold_ev(EDITORIAL_POST_APPROVED, &appr, sizeof appr);
    memset(&due, 0, sizeof due);
    make_id(due.pub_id, 0x30, 1);
    make_id(due.post_id, 0x10, 1);
    due.revision = 1;
    due.channel = 1;
    due.mode = 1;
    fold_ev(EDITORIAL_PUB_DUE, &due, sizeof due);
}

static void t_approval_drops_when_image_url_changes(ctest_t *test) {
    uint8_t pub_id[16];
    test_event_spec old_spec = {.title = "Photo", .variant = "portrait",
                                .url = "https://media.club.example/events/old.jpg",
                                .start_utc = 1811282400, .end_utc = 1811296800};
    test_event_spec new_spec = {.title = "Photo", .variant = "portrait",
                                .url = "https://media.club.example/events/new.jpg",
                                .start_utc = 1811282400, .end_utc = 1811296800};
    memset(&state, 0, sizeof state);
    make_id(pub_id, 0x30, 1);
    push_rule();
    push_event_and_image(&old_spec);
    push_pictured_approve_due("Photo post", "portrait", NULL);
    CHECK(test, posting_content_lookup(&state, pub_id, &view));
    CHECK_EQ_U64(test, view.approved, 1);
    push_event_and_image(&new_spec);
    CHECK(test, posting_content_lookup(&state, pub_id, &view));
    CHECK_EQ_U64(test, view.approved, 0);
}

static void t_an_approval_in_the_old_form_never_sends(ctest_t *test) {
    uint8_t pub_id[16];
    uint8_t post_id[16];
    posting_content_approval found;
    test_event_spec spec = {.title = "Photo", .variant = "portrait", .url = "https://media.club.example/events/old.jpg",
                            .start_utc = 1811282400, .end_utc = 1811296800};
    memset(&state, 0, sizeof state);
    make_id(pub_id, 0x30, 1);
    make_id(post_id, 0x10, 1);
    push_event_and_image(&spec);
    push_pictured_approve_due("Photo post", "portrait", spec.url);
    CHECK(test, posting_content_lookup(&state, pub_id, &view));
    CHECK_EQ_U64(test, view.approved, 0);
    CHECK_EQ_U64(test, view.approved_edit, 0);
    CHECK(test, posting_content_approval_of(&state, post_id, &found));
    CHECK_EQ_U64(test, found.send_why, 2);
}

static void seed_desk_test_content(void) {
    calendar_event_content_set body = {0};
    unsigned char raw[sizeof body + 20u];
    test_event_spec spec = {.title = "Desk", .variant = "portrait",
                            .url = "https://media.club.example/events/d.jpg",
                            .start_utc = 1800127800, .end_utc = 1800149400};
    editorial_rule_zone_set zone = {.std_offset_s = 7200, .dst_offset_s = 7200};
    push_event_and_image(&spec);
    fold_ev(EDITORIAL_RULE_ZONE_SET, &zone, sizeof zone);
    make_id(body.event_id, 0x20, 1);
    body.djs_bytes = 5u;
    body.short_description_en_bytes = 4u;
    body.dress_code_bytes = 6u;
    memcpy(raw, &body, sizeof body);
    memcpy(raw + sizeof body, "DJ AxTeasCasual", 15u);
    fold_ev(POSTING_FOREIGN_CALENDAR_EVENT_CONTENT_SET, raw, (uint32_t)sizeof body + 15u);
}

static void t_desk_facts_resolves_lang_zone_and_absent_event(ctest_t *test) {
    uint8_t pub_id[16];
    posting_content_desk_data facts;
    memset(&state, 0, sizeof state);
    make_id(pub_id, 0x30, 1);
    push_draft_approve_due("Desk post", "portrait", 1, false);
    memset(state.events, 0, sizeof state.events);
    CHECK(test, posting_content_desk_facts(&state, pub_id, &facts));
    CHECK_EQ_U64(test, facts.title.len, 0u);
    CHECK_EQ_U64(test, facts.has_start_local, 0u);
    CHECK_EQ_MEM(test, facts.post_text.ptr, facts.post_text.len, "Desk post", 9u);
    seed_desk_test_content();
    CHECK(test, posting_content_desk_facts(&state, pub_id, &facts));
    CHECK_EQ_MEM(test, facts.title.ptr, facts.title.len, "Desk", 4u);
    CHECK_EQ_MEM(test, facts.lineup.ptr, facts.lineup.len, "DJ Ax", 5u);
    CHECK_EQ_MEM(test, facts.short_text.ptr, facts.short_text.len, "Teas", 4u);
    CHECK_EQ_MEM(test, facts.dress_code.ptr, facts.dress_code.len, "Casual", 6u);
    CHECK_EQ_U64(test, facts.has_start_local, 1u);
    CHECK_EQ_U64(test, facts.start_local.hour, 21u);
    CHECK_EQ_U64(test, facts.has_end_local, 1u);
    CHECK_EQ_U64(test, facts.end_local.hour, 3u);
}


static void t_role_fold_sets_updates_clears_and_caps(ctest_t *test) {
    editorial_posting_editor_set event;
    memset(&state, 0, sizeof state);
    memset(&event, 0, sizeof event);
    event.person = 12u;
    event.role = POSTING_ROLE_EDITOR;
    fold_ev(EDITORIAL_POSTING_EDITOR_SET, &event, sizeof event);
    CHECK_EQ_U64(test, posting_content_role_of(&state, 12u), 2u);
    event.role = POSTING_ROLE_READER;
    fold_ev(EDITORIAL_POSTING_EDITOR_SET, &event, sizeof event);
    CHECK_EQ_U64(test, posting_content_role_of(&state, 12u), 1u);
    event.role = POSTING_ROLE_NONE;
    fold_ev(EDITORIAL_POSTING_EDITOR_SET, &event, sizeof event);
    CHECK_EQ_U64(test, posting_content_role_of(&state, 12u), 0u);
    event.role = POSTING_ROLE_EDITOR;
    event.person = 0u;
    fold_ev(EDITORIAL_POSTING_EDITOR_SET, &event, sizeof event);
    CHECK_EQ_U64(test, posting_content_counts_of(&state).unapplied, 1u);
    for (uint32_t person = 1u; person <= 129u; person++) {
        event.person = person;
        fold_ev(EDITORIAL_POSTING_EDITOR_SET, &event, sizeof event);
    }
    CHECK_EQ_U64(test, posting_content_role_of(&state, 128u), 2u);
    CHECK_EQ_U64(test, posting_content_role_of(&state, 129u), 0u);
    CHECK_EQ_U64(test, posting_content_counts_of(&state).unapplied, 2u);
}

static void t_role_fact_with_reserved_bytes_changes_nothing(ctest_t *test) {
    editorial_posting_editor_set event = {.person = 12u, .role = POSTING_ROLE_EDITOR, .reserved = {0u, 0u, 1u}};
    memset(&state, 0, sizeof state);
    fold_ev(EDITORIAL_POSTING_EDITOR_SET, &event, sizeof event);
    CHECK_EQ_U64(test, posting_content_role_of(&state, 12u), 0u);
    CHECK_EQ_U64(test, posting_content_counts_of(&state).unapplied, 1u);
}

static void t_follow_op_copies_remote_id_to_publication(ctest_t *test) {
    editorial_pub_follow_op operation;
    uint8_t pub_id[16];
    char raw[sizeof operation + 4u];
    memset(&state, 0, sizeof state);
    make_id(pub_id, 0x30, 1);
    push_draft_approve_due("Desk post", "portrait", 1, false);
    memset(&operation, 0, sizeof operation);
    make_id(operation.pub_id, 0x30, 1);
    make_id(operation.old_pub_id, 0x30, 1);
    make_id(operation.post_id, 0x10, 1);
    operation.revision = 1u;
    operation.operation = EDITORIAL_FOLLOW_OP_EDIT;
    operation.channel = 1u;
    operation.remote_id_bytes = 4u;
    memcpy(raw, &operation, sizeof operation);
    memcpy(raw + sizeof operation, "rem1", 4u);
    fold_ev(EDITORIAL_PUB_FOLLOW_OP, raw, sizeof raw);
    CHECK_EQ_U64(test, posting_content_lookup(&state, pub_id, &view), 1u);
    CHECK_EQ_U64(test, view.has_remote_id, 1u);
    CHECK_EQ_U64(test, view.remote_id.len, 4u);
    CHECK_EQ_MEM(test, view.remote_id.ptr, 4u, "rem1", 4u);
    operation.remote_id_bytes = 5u;
    memcpy(raw, &operation, sizeof operation);
    fold_ev(EDITORIAL_PUB_FOLLOW_OP, raw, sizeof raw);
    CHECK_EQ_U64(test, posting_content_counts_of(&state).unapplied, 1u);
}

CTEST_SUITE("posting_content",
            {"lookup_requires_image_base", t_lookup_requires_image_base},
            {"story_setting_resolves_route_then_channel", t_story_setting_resolves_route_then_channel},
            {"post_story_lookup_uses_route_and_channel_defaults",
             t_post_story_lookup_uses_route_and_channel_defaults},
            {"story_setting_rejects_invalid_and_ignores_bad_lookup",
             t_story_setting_rejects_invalid_and_ignores_bad_lookup},
            {"tampered_approval_hash_marks_unapproved", t_tampered_approval_hash_marks_unapproved},
            {"zone_offsets_follow_dst_and_route_slot_overrides_default",
             t_zone_offsets_follow_dst_and_route_slot_overrides_default},
            {"missing_image_base_prefix_boundary_and_clear",
             t_missing_image_base_prefix_boundary_and_clear},
            {"an_approval_in_the_old_form_never_sends", t_an_approval_in_the_old_form_never_sends},
            {"approval_drops_when_image_url_changes", t_approval_drops_when_image_url_changes},
            {"desk_facts_resolves_lang_zone_and_absent_event",
             t_desk_facts_resolves_lang_zone_and_absent_event},
            {"role_fact_with_reserved_bytes_changes_nothing", t_role_fact_with_reserved_bytes_changes_nothing},
            {"role_fold_sets_updates_clears_and_caps", t_role_fold_sets_updates_clears_and_caps},
            {"follow_op_copies_remote_id_to_publication", t_follow_op_copies_remote_id_to_publication})
