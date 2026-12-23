#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "drafting_audit_helpers.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"

static drafting_state drafting_audit_selector_state;
static drafting_event drafting_audit_selector_event;
static draft_form_room selector_room;
static draft_form_draft selector_draft;

static void drafting_audit_selector_route(ctest_t *test, uint16_t route_id, uint8_t channel) {
    editorial_route_set event;
    memset(&event, 0, sizeof event);
    event.route_id = route_id;
    event.channel = channel;
    event.brand = 1;
    event.kind_mask = 1;
    event.enabled = 1;
    event.lang[0] = 'e';
    event.lang[1] = 'n';
    CHECK(test, drafting_audit_fold_raw(&drafting_audit_selector_state, EDITORIAL_ROUTE_SET, sizeof event, &event));
}

static void drafting_audit_selector_channel(ctest_t *test, uint8_t channel) {
    editorial_channel_set event;
    unsigned char payload[16];
    memset(&event, 0, sizeof event);
    event.channel = channel;
    event.mode = 1;
    event.enabled = 1;
    event.lang_count = 1;
    event.name_bytes = 1;
    memset(payload, 0, sizeof payload);
    memcpy(payload, &event, sizeof event);
    payload[sizeof event] = 'c';
    CHECK(test, drafting_audit_fold_raw(&drafting_audit_selector_state, EDITORIAL_CHANNEL_SET,
                                        (uint32_t)(sizeof event + 1), payload));
}

static void drafting_audit_selector_post(ctest_t *test, uint32_t number, uint32_t event_number, uint8_t channel) {
    editorial_post_drafted event;
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.post_id, number);
    drafting_audit_fill_id(event.event_id, event_number);
    event.revision = 1;
    event.channel = channel;
    event.brand = 1;
    event.kind = 0;
    event.lang[0] = 'e';
    event.lang[1] = 'n';
    event.origin = 1;
    CHECK(test, drafting_audit_fold_raw(&drafting_audit_selector_state, EDITORIAL_POST_DRAFTED, sizeof event, &event));
}

static void t_post_id_argument_refusals(ctest_t *test) {
    uint8_t event_id[16];
    uint8_t out[16];
    drafting_audit_fill_id(event_id, 1);
    memset(out, 0xAA, sizeof out);
    CHECK(test, !drafting_post_id(NULL, 1, "en", out));
    CHECK(test, !drafting_post_id(event_id, 1, NULL, out));
    CHECK(test, !drafting_post_id(event_id, 1, "en", NULL));
    CHECK(test, !drafting_post_id(event_id, 0, "en", out));
    CHECK(test, !drafting_post_id(event_id, 17, "en", out));
    CHECK(test, !drafting_post_id(event_id, 1, "EN", out));
    CHECK(test, !drafting_post_id(event_id, 1, "e1", out));
    CHECK_EQ_U64(test, out[0], 0xAAu);
}

static void t_hash_and_assemble_argument_refusals(ctest_t *test) {
    uint8_t hash[32];
    const draft_form_aim english = drafting_bench_aim(1, "en");
    memset(&drafting_audit_selector_event, 0, sizeof drafting_audit_selector_event);
    memset(hash, 0xAA, sizeof hash);
    CHECK(test, !drafting_source_hash(NULL, english, hash));
    CHECK(test, !drafting_source_hash(&drafting_audit_selector_event, drafting_bench_aim(1, "\0"), hash));
    CHECK(test, !drafting_source_hash(&drafting_audit_selector_event, english, NULL));
    CHECK(test, !drafting_source_hash(&drafting_audit_selector_event, drafting_bench_aim(1, "EN"), hash));
    CHECK_EQ_U64(test, hash[0], 0xAAu);
    CHECK_EQ_U64(test, drafting_build(NULL, english, &selector_room, &selector_draft), DRAFT_FORM_BAD_REQUEST);
    CHECK_EQ_U64(test, drafting_build(NULL, english, NULL, NULL), DRAFT_FORM_BAD_REQUEST);
    CHECK_EQ_U64(test, drafting_build(&drafting_audit_selector_event, drafting_bench_aim(1, "\0"), &selector_room,
                                      &selector_draft), DRAFT_FORM_BAD_REQUEST);
    CHECK_EQ_U64(test, drafting_build(&drafting_audit_selector_event, english, &selector_room, NULL),
                 DRAFT_FORM_BAD_REQUEST);
    CHECK_EQ_U64(test, drafting_build(&drafting_audit_selector_event, english, NULL, NULL), DRAFT_FORM_READY);
}

static void t_public_field_helpers_refusals(ctest_t *test) {
    static drafting_event event;
    memset(&event, 0, sizeof event);
    drafting_init(NULL);
    CHECK_EQ_U64(test, drafting_event_cut_mask(NULL), 0);
    CHECK_EQ_U64(test, drafting_cut_mask_for_lang(NULL, "en"), 0);
    CHECK(test, !drafting_has_field_lengths(NULL));
    CHECK(test, !drafting_has_field_lengths(&event));
    event.has_content = 1;
    event.djs_bytes = 1;
    CHECK(test, drafting_has_field_lengths(&event));
    event.has_content = 0;
    event.has_tickets = 1;
    event.tickets_count = 1;
    CHECK(test, drafting_has_field_lengths(&event));
    CHECK_EQ_U64(test, drafting_used_fields(NULL, drafting_bench_aim(1, "en"), 1), 0);
    CHECK_EQ_U64(test, drafting_used_fields(&event, drafting_bench_aim(1, "\0"), 1), 0);
    CHECK_EQ_U64(test, drafting_used_fields(&event, drafting_bench_aim(1, "EN"), 1), 0);
    CHECK_EQ_U64(test, drafting_used_fields(&event, drafting_bench_aim(1, "e1"), 1), 0);
}

static void t_select_images_refusals_and_null_zeroing(ctest_t *test) {
    memset(&drafting_audit_selector_event, 0, sizeof drafting_audit_selector_event);
    memset(&selector_draft, 0xAA, sizeof selector_draft);
    CHECK_EQ_U64(test, drafting_build(&drafting_audit_selector_event, drafting_bench_aim(1, "en"), &selector_room,
                                      &selector_draft), DRAFT_FORM_READY);
    CHECK_EQ_U64(test, selector_draft.image_count, 0);
    CHECK_EQ_U64(test, selector_draft.images[0], 0);
    CHECK_EQ_U64(test, selector_draft.images[127], 0);
}

static void t_select_images_skips_invalid_variants_and_caps_four(ctest_t *test) {
    static const char *const names[6] = {"one", "two", "Bad", "three", "four", "five"};
    static const uint8_t lengths[6] = {3u, 3u, 3u, 5u, 4u, 4u};
    static const uint16_t orders[6] = {10u, 20u, 5u, 30u, 40u, 50u};
    const char *out = selector_draft.images;
    memset(&drafting_audit_selector_event, 0, sizeof drafting_audit_selector_event);
    drafting_audit_selector_event.has_images = 1u;
    drafting_audit_selector_event.images_count = 6u;
    for (uint32_t index = 0; index < 6u; index++) {
        memcpy(drafting_audit_selector_event.images[index].variant, names[index], lengths[index]);
        drafting_audit_selector_event.images[index].var_len = lengths[index];
        drafting_audit_selector_event.images[index].order = orders[index];
    }
    CHECK_EQ_U64(test, drafting_build(&drafting_audit_selector_event, drafting_bench_aim(1, "en"), &selector_room,
                                      &selector_draft), DRAFT_FORM_READY);
    CHECK_EQ_U64(test, selector_draft.image_count, 4);
    CHECK_EQ_STR(test, out, "one");
    CHECK_EQ_STR(test, out + 32, "two");
    CHECK_EQ_STR(test, out + 64, "three");
    CHECK_EQ_STR(test, out + 96, "four");
}

static void t_selectors_expose_null_defaults(ctest_t *test) {
    uint8_t event_channels[4];
    uint8_t event_id[16];
    drafting_init(&drafting_audit_selector_state);
    drafting_audit_fill_id(event_id, 1);
    CHECK_EQ_U64(test, drafting_window_days(NULL), 30);
    drafting_audit_selector_state.window_days = 0;
    CHECK_EQ_U64(test, drafting_window_days(&drafting_audit_selector_state), 30);
    drafting_audit_selector_state.window_days = 366;
    CHECK_EQ_U64(test, drafting_window_days(&drafting_audit_selector_state), 30);
    CHECK_EQ_U64(test, drafting_routes(NULL, NULL, 0), 0);
    CHECK_EQ_U64(test, drafting_channels(NULL, NULL, 0), 0);
    CHECK_EQ_U64(test, drafting_event_channels(NULL, event_id, event_channels, 4), 0);
    CHECK_EQ_U64(test, drafting_event_channels(&drafting_audit_selector_state, NULL, event_channels, 4), 0);
    CHECK_EQ_U64(test, drafting_waiting_count(NULL), 0);
    CHECK_EQ_U64(test, drafting_live_changed_count(NULL, NULL), 0);
    CHECK_EQ_U64(test, drafting_attention_count(NULL), 0);
    CHECK_EQ_U64(test, drafting_unapplied_count(NULL), 0);
    CHECK(test, drafting_event_find(NULL, event_id) == NULL);
    CHECK(test, drafting_post_find(NULL, event_id) == NULL);
    CHECK(test, drafting_pub_find(NULL, event_id) == NULL);
    CHECK(test, drafting_event_find(&drafting_audit_selector_state, NULL) == NULL);
}

static void t_selectors_route_channel_event_channel_caps(ctest_t *test) {
    drafting_route routes[1];
    drafting_channel channels[1];
    uint8_t event_channels[1];
    uint8_t event_id[16];
    drafting_init(&drafting_audit_selector_state);
    drafting_audit_fill_id(event_id, 1);
    drafting_audit_selector_route(test, 2, 1);
    drafting_audit_selector_route(test, 1, 3);
    drafting_audit_selector_channel(test, 3);
    drafting_audit_selector_channel(test, 1);
    drafting_audit_selector_post(test, 1, 1, 3);
    drafting_audit_selector_post(test, 2, 1, 1);
    CHECK_EQ_U64(test, drafting_routes(&drafting_audit_selector_state, routes, 1), 2);
    CHECK_EQ_U64(test, routes[0].route_id, 1);
    CHECK_EQ_U64(test, drafting_channels(&drafting_audit_selector_state, channels, 1), 2);
    CHECK_EQ_U64(test, channels[0].channel, 1);
    CHECK_EQ_U64(test, drafting_event_channels(&drafting_audit_selector_state, event_id, event_channels, 1), 2);
    CHECK_EQ_U64(test, event_channels[0], 1);
    CHECK(test, drafting_routes(&drafting_audit_selector_state, NULL, 0) == 2);
    CHECK(test, drafting_channels(&drafting_audit_selector_state, NULL, 0) == 2);
    CHECK(test, drafting_event_channels(&drafting_audit_selector_state, event_id, NULL, 0) == 2);
    CHECK_EQ_U64(test, drafting_event_channels(&drafting_audit_selector_state, event_id, event_channels, 0), 2);
}

static void t_assemble_text_keeps_cut_suffix_at_utf8_boundary(ctest_t *test) {
    static const unsigned char cyrillic[2] = {0xD0u, 0xAFu};
    memset(&drafting_audit_selector_event, 0, sizeof drafting_audit_selector_event);
    drafting_audit_selector_event.has_content = 1u;
    drafting_audit_selector_event.has_images = 1u;
    drafting_audit_selector_event.images_cut = 1u;
    drafting_audit_selector_event.description_bg_bytes = 8180u;
    memset(drafting_audit_selector_event.description_bg, 'a', 8178);
    memcpy(drafting_audit_selector_event.description_bg + 8178, cyrillic, 2);
    memset(&selector_room, 0, sizeof selector_room);
    CHECK_EQ_U64(test, drafting_build(&drafting_audit_selector_event, drafting_bench_aim(1, "bg"), &selector_room,
                                      &selector_draft), DRAFT_FORM_READY);
    CHECK_EQ_U64(test, selector_draft.text_bytes, 8191);
    CHECK_EQ_STR(test, selector_room.suffix, "Cut: images");
    CHECK(test, strstr(selector_room.text, "Cut: images") != NULL);
    CHECK_EQ_U64(test, (unsigned char)selector_room.text[8178], '\n');
}

CTEST_SUITE("drafting_audit_selectors",
            {"post_id_argument_refusals", t_post_id_argument_refusals},
            {"hash_and_assemble_argument_refusals", t_hash_and_assemble_argument_refusals},
            {"public_field_helpers_refusals", t_public_field_helpers_refusals},
            {"select_images_refusals_and_null_zeroing", t_select_images_refusals_and_null_zeroing},
            {"select_images_skips_invalid_variants_and_caps_four",
             t_select_images_skips_invalid_variants_and_caps_four},
            {"selectors_expose_null_defaults", t_selectors_expose_null_defaults},
            {"selectors_route_channel_event_channel_caps", t_selectors_route_channel_event_channel_caps},
            {"assemble_text_keeps_cut_suffix_at_utf8_boundary",
             t_assemble_text_keeps_cut_suffix_at_utf8_boundary})
