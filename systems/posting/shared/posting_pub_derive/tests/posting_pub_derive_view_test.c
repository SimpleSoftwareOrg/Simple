#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

static char pub_derive_test_small[70];
static char pub_derive_test_remote[128];
static char pub_derive_test_url[512];
static char pub_derive_test_long_remote[140];
static char pub_derive_test_long_url[520];
static publications_channel pub_derive_test_channels[16];
static publications_channel_view pub_derive_test_channel_views[8];
static publications_unknown_view pub_derive_test_unknown_views[8];
static const uint8_t pub_derive_test_view_pub_id[16] = {
    0x20u, 0x21u, 0x22u, 0x23u, 0x24u, 0x25u, 0x26u, 0x27u,
    0x28u, 0x29u, 0x2Au, 0x2Bu, 0x2Cu, 0x2Du, 0x2Eu, 0x2Fu
};

static publications_channel_view pub_derive_test_channel_item(uint8_t channel, uint32_t revision) {
    publications_channel_view item = {0};
    item.channel = channel;
    item.revision = revision;
    item.pub_id[0] = channel;
    return item;
}

static publications_unknown_view pub_derive_test_unknown_item(const publications_record *record,
                                                              int64_t next_check, uint8_t channel) {
    publications_unknown_view item = posting_pub_unknown_view_build(record);
    item.next_check_utc = next_check;
    item.channel = channel;
    return item;
}

static void t_pub_derive_posting_pub_bounded_slice_edges(ctest_t *test) {
    core_str_t slice = posting_pub_bounded_slice(pub_derive_test_small, 0u, 64u);
    CHECK_EQ_U64(test, slice.len, 0);
    CHECK_EQ_U64(test, slice.ptr == pub_derive_test_small, 1);
    slice = posting_pub_bounded_slice(pub_derive_test_small, 64u, 64u);
    CHECK_EQ_U64(test, slice.len, 64);
    slice = posting_pub_bounded_slice(pub_derive_test_small, 65u, 64u);
    CHECK_EQ_U64(test, slice.len, 64);
    slice = posting_pub_bounded_slice(pub_derive_test_small, 65535u, 64u);
    CHECK_EQ_U64(test, slice.len, 64);
    slice = posting_pub_bounded_slice(pub_derive_test_small, 5u, 0u);
    CHECK_EQ_U64(test, slice.len, 0);
    slice = posting_pub_bounded_slice(NULL, 0u, 64u);
    CHECK_EQ_U64(test, slice.ptr == NULL, 1);
    CHECK_EQ_U64(test, slice.len, 0);
}

static void t_pub_derive_posting_pub_desk_slice_edges(ctest_t *test) {
    core_str_t slice = posting_pub_desk_slice(NULL, 1u, 64u);
    CHECK_EQ_U64(test, slice.ptr == NULL, 1);
    CHECK_EQ_U64(test, slice.len, 0);
    slice = posting_pub_desk_slice(pub_derive_test_small, 0u, 64u);
    CHECK_EQ_U64(test, slice.ptr == NULL, 1);
    CHECK_EQ_U64(test, slice.len, 0);
    slice = posting_pub_desk_slice(pub_derive_test_small, 64u, 64u);
    CHECK_EQ_U64(test, slice.ptr == pub_derive_test_small, 1);
    CHECK_EQ_U64(test, slice.len, 64);
    slice = posting_pub_desk_slice(pub_derive_test_small, 65u, 64u);
    CHECK_EQ_U64(test, slice.ptr == NULL, 1);
    CHECK_EQ_U64(test, slice.len, 0);
    slice = posting_pub_desk_slice(pub_derive_test_small, 1u, 0u);
    CHECK_EQ_U64(test, slice.ptr == NULL, 1);
    slice = posting_pub_desk_slice(pub_derive_test_small, 10u, 64u);
    CHECK_EQ_U64(test, slice.ptr == pub_derive_test_small, 1);
    CHECK_EQ_U64(test, slice.len, 10);
}

static void t_pub_derive_posting_pub_desk_is_bg_edges(ctest_t *test) {
    CHECK_EQ_U64(test, posting_pub_desk_is_bg("bg"), 1);
    CHECK_EQ_U64(test, posting_pub_desk_is_bg("bgx"), 1);
    CHECK_EQ_U64(test, posting_pub_desk_is_bg("BG"), 0);
    CHECK_EQ_U64(test, posting_pub_desk_is_bg("be"), 0);
    CHECK_EQ_U64(test, posting_pub_desk_is_bg("ug"), 0);
    CHECK_EQ_U64(test, posting_pub_desk_is_bg("bG"), 0);
}

static void t_pub_derive_posting_pub_channel_view_build_empty_input(ctest_t *test) {
    publications_record record = {0};
    publications_channel_view view = posting_pub_channel_view_build(&record, NULL, NULL);
    CHECK_EQ_U64(test, view.remote_id.ptr == NULL, 1);
    CHECK_EQ_U64(test, view.remote_id.len, 0);
    CHECK_EQ_U64(test, view.url.ptr == NULL, 1);
    CHECK_EQ_U64(test, view.url.len, 0);
    CHECK_EQ_U64(test, publications_all_zero(view.pub_id, 16u), 1);
    CHECK_EQ_U64(test, view.revision, 0);
    CHECK_EQ_U64(test, view.channel, 0);
    CHECK_EQ_U64(test, view.state, 0);
    CHECK_EQ_U64(test, view.confirmed, 0);
    view = posting_pub_channel_view_build(&record, pub_derive_test_remote, pub_derive_test_url);
    CHECK_EQ_U64(test, view.remote_id.ptr == pub_derive_test_remote, 1);
    CHECK_EQ_U64(test, view.remote_id.len, 0);
    CHECK_EQ_U64(test, view.url.ptr == pub_derive_test_url, 1);
    CHECK_EQ_U64(test, view.url.len, 0);
}

static void t_pub_derive_posting_pub_channel_view_build_full_capacity(ctest_t *test) {
    publications_record record = {0};
    publications_channel_view view;
    memset(pub_derive_test_remote, 'r', sizeof pub_derive_test_remote);
    memset(pub_derive_test_url, 'u', sizeof pub_derive_test_url);
    memcpy(record.pub_id, pub_derive_test_view_pub_id, 16u);
    record.revision = 0x01020304u;
    record.channel = 16u;
    record.state = 6u;
    record.confirmed = 1u;
    record.remote_id_bytes = 128u;
    record.url_bytes = 512u;
    view = posting_pub_channel_view_build(&record, pub_derive_test_remote, pub_derive_test_url);
    CHECK_EQ_MEM(test, view.pub_id, 16u, record.pub_id, 16u);
    CHECK_EQ_U64(test, view.remote_id.ptr == pub_derive_test_remote, 1);
    CHECK_EQ_U64(test, view.remote_id.len, 128);
    CHECK_EQ_MEM(test, view.remote_id.ptr, 128u, pub_derive_test_remote, 128u);
    CHECK_EQ_U64(test, view.url.ptr == pub_derive_test_url, 1);
    CHECK_EQ_U64(test, view.url.len, 512);
    CHECK_EQ_MEM(test, view.url.ptr, 512u, pub_derive_test_url, 512u);
    CHECK_EQ_U64(test, view.revision, 0x01020304u);
    CHECK_EQ_U64(test, view.channel, 16);
    CHECK_EQ_U64(test, view.state, 6);
    CHECK_EQ_U64(test, view.confirmed, 1);
}

static void t_pub_derive_posting_pub_channel_view_build_over_capacity(ctest_t *test) {
    publications_record record = {0};
    publications_channel_view view;
    record.remote_id_bytes = 129u;
    record.url_bytes = 513u;
    view = posting_pub_channel_view_build(&record, pub_derive_test_long_remote, pub_derive_test_long_url);
    CHECK_EQ_U64(test, view.remote_id.len, 128);
    CHECK_EQ_U64(test, view.url.len, 512);
    record.remote_id_bytes = 65535u;
    record.url_bytes = 65535u;
    view = posting_pub_channel_view_build(&record, pub_derive_test_long_remote, pub_derive_test_long_url);
    CHECK_EQ_U64(test, view.remote_id.len, 128);
    CHECK_EQ_U64(test, view.url.len, 512);
}

static void t_pub_derive_posting_pub_unknown_view_build_empty_input(ctest_t *test) {
    publications_record record = {0};
    publications_unknown_view view = posting_pub_unknown_view_build(&record);
    CHECK_EQ_U64(test, view.record == &record, 1);
    CHECK_EQ_I64(test, view.next_check_utc, 0);
    CHECK_EQ_U64(test, view.checks_done, 0);
    CHECK_EQ_U64(test, view.reason, 0);
    CHECK_EQ_U64(test, view.channel, 0);
    CHECK_EQ_U64(test, view.reserved[0], 0);
}

static void t_pub_derive_posting_pub_unknown_view_build_full_capacity(ctest_t *test) {
    publications_record record = {0};
    publications_unknown_view view;
    record.next_check_utc = INT64_MAX;
    record.checks_done = 16u;
    record.reason = 5u;
    record.channel = 16u;
    record.state = 3u;
    record.remote_id_bytes = 128u;
    view = posting_pub_unknown_view_build(&record);
    CHECK_EQ_U64(test, view.record == &record, 1);
    CHECK_EQ_I64(test, view.next_check_utc, INT64_MAX);
    CHECK_EQ_U64(test, view.checks_done, 16);
    CHECK_EQ_U64(test, view.reason, 5);
    CHECK_EQ_U64(test, view.channel, 16);
    CHECK_EQ_U64(test, view.reserved[0], 0);
}

static void t_pub_derive_posting_pub_unknown_view_build_over_capacity(ctest_t *test) {
    publications_record record = {0};
    publications_unknown_view view;
    record.next_check_utc = INT64_MIN;
    record.checks_done = 17u;
    record.reason = 6u;
    record.channel = 17u;
    view = posting_pub_unknown_view_build(&record);
    CHECK_EQ_I64(test, view.next_check_utc, INT64_MIN);
    CHECK_EQ_U64(test, view.checks_done, 17);
    CHECK_EQ_U64(test, view.reason, 6);
    CHECK_EQ_U64(test, view.channel, 17);
}

static void t_pub_derive_posting_pub_channel_of_lookup(ctest_t *test) {
    memset(pub_derive_test_channels, 0, sizeof pub_derive_test_channels);
    for (uint32_t index = 0u; index < 16u; index++) {
        pub_derive_test_channels[index].channel = (uint8_t)(index + 1u);
        pub_derive_test_channels[index].has_desc = 1u;
        pub_derive_test_channels[index].outcome_class = (uint8_t)(index + 1u);
    }
    CHECK_EQ_U64(test, posting_pub_channel_of(pub_derive_test_channels, 1u) == &pub_derive_test_channels[0], 1);
    CHECK_EQ_U64(test, posting_pub_channel_of(pub_derive_test_channels, 16u) == &pub_derive_test_channels[15], 1);
    CHECK_EQ_U64(test, posting_pub_channel_of(pub_derive_test_channels, 0u) == NULL, 1);
    CHECK_EQ_U64(test, posting_pub_channel_of(pub_derive_test_channels, 17u) == NULL, 1);
    CHECK_EQ_U64(test, posting_pub_channel_of(pub_derive_test_channels, 255u) == NULL, 1);
    CHECK_EQ_U64(test, posting_pub_channel_of(NULL, 1u) == NULL, 1);
    pub_derive_test_channels[4].channel = 0u;
    CHECK_EQ_U64(test, posting_pub_channel_of(pub_derive_test_channels, 5u) == NULL, 1);
}

static void t_pub_derive_posting_pub_outcome_class_edges(ctest_t *test) {
    publications_channel channel = {0};
    CHECK_EQ_U64(test, posting_pub_outcome_class(NULL), 255);
    channel.has_desc = 0u;
    channel.outcome_class = 7u;
    CHECK_EQ_U64(test, posting_pub_outcome_class(&channel), 255);
    channel.has_desc = 1u;
    channel.outcome_class = 0u;
    CHECK_EQ_U64(test, posting_pub_outcome_class(&channel), 0);
    channel.outcome_class = 7u;
    CHECK_EQ_U64(test, posting_pub_outcome_class(&channel), 7);
    channel.has_desc = 2u;
    channel.outcome_class = 3u;
    CHECK_EQ_U64(test, posting_pub_outcome_class(&channel), 3);
}

static void t_pub_derive_posting_pub_insert_channel_view_empty_input(ctest_t *test) {
    size_t written = 0u;
    publications_channel_view item = pub_derive_test_channel_item(5u, 2u);
    memset(pub_derive_test_channel_views, 0, sizeof pub_derive_test_channel_views);
    posting_pub_insert_channel_view(pub_derive_test_channel_views, 4u, &written, &item);
    CHECK_EQ_U64(test, written, 1);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[0].channel, 5);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[0].revision, 2);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[0].pub_id[0], 5);
    written = 0u;
    posting_pub_insert_channel_view(NULL, 0u, &written, &item);
    CHECK_EQ_U64(test, written, 0);
}

static void t_pub_derive_posting_pub_insert_channel_view_full_capacity(ctest_t *test) {
    publications_channel_view first = pub_derive_test_channel_item(2u, 2u);
    publications_channel_view second = pub_derive_test_channel_item(2u, 1u);
    publications_channel_view third = pub_derive_test_channel_item(1u, 5u);
    publications_channel_view fourth = pub_derive_test_channel_item(3u, 1u);
    size_t written = 0u;
    memset(pub_derive_test_channel_views, 0, sizeof pub_derive_test_channel_views);
    posting_pub_insert_channel_view(pub_derive_test_channel_views, 4u, &written, &first);
    posting_pub_insert_channel_view(pub_derive_test_channel_views, 4u, &written, &second);
    posting_pub_insert_channel_view(pub_derive_test_channel_views, 4u, &written, &third);
    posting_pub_insert_channel_view(pub_derive_test_channel_views, 4u, &written, &fourth);
    CHECK_EQ_U64(test, written, 4);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[0].channel, 1);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[0].revision, 5);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[1].channel, 2);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[1].revision, 1);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[2].channel, 2);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[2].revision, 2);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[3].channel, 3);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[3].revision, 1);
}

static void t_pub_derive_posting_pub_insert_channel_view_over_capacity(ctest_t *test) {
    size_t written = 0u;
    publications_channel_view first = pub_derive_test_channel_item(1u, 2u);
    publications_channel_view second = pub_derive_test_channel_item(2u, 1u);
    publications_channel_view third = pub_derive_test_channel_item(3u, 1u);
    publications_channel_view later = pub_derive_test_channel_item(4u, 1u);
    publications_channel_view earlier = pub_derive_test_channel_item(2u, 0u);
    memset(pub_derive_test_channel_views, 0, sizeof pub_derive_test_channel_views);
    posting_pub_insert_channel_view(pub_derive_test_channel_views, 3u, &written, &first);
    posting_pub_insert_channel_view(pub_derive_test_channel_views, 3u, &written, &second);
    posting_pub_insert_channel_view(pub_derive_test_channel_views, 3u, &written, &third);
    posting_pub_insert_channel_view(pub_derive_test_channel_views, 3u, &written, &later);
    CHECK_EQ_U64(test, written, 3);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[2].channel, 3);
    posting_pub_insert_channel_view(pub_derive_test_channel_views, 3u, &written, &earlier);
    CHECK_EQ_U64(test, written, 3);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[0].channel, 1);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[0].revision, 2);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[1].channel, 2);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[1].revision, 0);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[2].channel, 2);
    CHECK_EQ_U64(test, pub_derive_test_channel_views[2].revision, 1);
}

static void t_pub_derive_posting_pub_insert_unknown_view_empty_input(ctest_t *test) {
    publications_record record = {0};
    publications_unknown_view item = pub_derive_test_unknown_item(&record, 500, 2u);
    size_t written = 0u;
    memset(pub_derive_test_unknown_views, 0, sizeof pub_derive_test_unknown_views);
    posting_pub_insert_unknown_view(pub_derive_test_unknown_views, 4u, &written, &item);
    CHECK_EQ_U64(test, written, 1);
    CHECK_EQ_I64(test, pub_derive_test_unknown_views[0].next_check_utc, 500);
    CHECK_EQ_U64(test, pub_derive_test_unknown_views[0].channel, 2);
    CHECK_EQ_U64(test, pub_derive_test_unknown_views[0].record == &record, 1);
    written = 0u;
    posting_pub_insert_unknown_view(NULL, 0u, &written, &item);
    CHECK_EQ_U64(test, written, 0);
}

static void t_pub_derive_posting_pub_insert_unknown_view_full_capacity(ctest_t *test) {
    publications_record record = {0};
    publications_unknown_view first = pub_derive_test_unknown_item(&record, 300, 1u);
    publications_unknown_view second = pub_derive_test_unknown_item(&record, 100, 2u);
    publications_unknown_view third = pub_derive_test_unknown_item(&record, 200, 3u);
    size_t written = 0u;
    memset(pub_derive_test_unknown_views, 0, sizeof pub_derive_test_unknown_views);
    posting_pub_insert_unknown_view(pub_derive_test_unknown_views, 3u, &written, &first);
    posting_pub_insert_unknown_view(pub_derive_test_unknown_views, 3u, &written, &second);
    posting_pub_insert_unknown_view(pub_derive_test_unknown_views, 3u, &written, &third);
    CHECK_EQ_U64(test, written, 3);
    CHECK_EQ_I64(test, pub_derive_test_unknown_views[0].next_check_utc, 100);
    CHECK_EQ_I64(test, pub_derive_test_unknown_views[1].next_check_utc, 200);
    CHECK_EQ_I64(test, pub_derive_test_unknown_views[2].next_check_utc, 300);
}

static void t_pub_derive_posting_pub_insert_unknown_view_over_capacity(ctest_t *test) {
    publications_record record = {0};
    publications_unknown_view first = pub_derive_test_unknown_item(&record, 100, 1u);
    publications_unknown_view second = pub_derive_test_unknown_item(&record, 200, 2u);
    publications_unknown_view third = pub_derive_test_unknown_item(&record, 300, 3u);
    publications_unknown_view later = pub_derive_test_unknown_item(&record, 400, 4u);
    publications_unknown_view earlier = pub_derive_test_unknown_item(&record, 150, 5u);
    size_t written = 0u;
    memset(pub_derive_test_unknown_views, 0, sizeof pub_derive_test_unknown_views);
    posting_pub_insert_unknown_view(pub_derive_test_unknown_views, 3u, &written, &first);
    posting_pub_insert_unknown_view(pub_derive_test_unknown_views, 3u, &written, &second);
    posting_pub_insert_unknown_view(pub_derive_test_unknown_views, 3u, &written, &third);
    posting_pub_insert_unknown_view(pub_derive_test_unknown_views, 3u, &written, &later);
    CHECK_EQ_U64(test, written, 3);
    CHECK_EQ_I64(test, pub_derive_test_unknown_views[2].next_check_utc, 300);
    posting_pub_insert_unknown_view(pub_derive_test_unknown_views, 3u, &written, &earlier);
    CHECK_EQ_U64(test, written, 3);
    CHECK_EQ_I64(test, pub_derive_test_unknown_views[0].next_check_utc, 100);
    CHECK_EQ_I64(test, pub_derive_test_unknown_views[1].next_check_utc, 150);
    CHECK_EQ_I64(test, pub_derive_test_unknown_views[2].next_check_utc, 200);
}

CTEST_SUITE("posting_pub_derive_view",
            {"posting_pub_bounded_slice_edges", t_pub_derive_posting_pub_bounded_slice_edges},
            {"posting_pub_desk_slice_edges", t_pub_derive_posting_pub_desk_slice_edges},
            {"posting_pub_desk_is_bg_edges", t_pub_derive_posting_pub_desk_is_bg_edges},
            {"posting_pub_channel_view_build_empty_input", t_pub_derive_posting_pub_channel_view_build_empty_input},
            {"posting_pub_channel_view_build_full_capacity",
             t_pub_derive_posting_pub_channel_view_build_full_capacity},
            {"posting_pub_channel_view_build_over_capacity",
             t_pub_derive_posting_pub_channel_view_build_over_capacity},
            {"posting_pub_unknown_view_build_empty_input", t_pub_derive_posting_pub_unknown_view_build_empty_input},
            {"posting_pub_unknown_view_build_full_capacity",
             t_pub_derive_posting_pub_unknown_view_build_full_capacity},
            {"posting_pub_unknown_view_build_over_capacity",
             t_pub_derive_posting_pub_unknown_view_build_over_capacity},
            {"posting_pub_channel_of_lookup", t_pub_derive_posting_pub_channel_of_lookup},
            {"posting_pub_outcome_class_edges", t_pub_derive_posting_pub_outcome_class_edges},
            {"posting_pub_insert_channel_view_empty_input",
             t_pub_derive_posting_pub_insert_channel_view_empty_input},
            {"posting_pub_insert_channel_view_full_capacity",
             t_pub_derive_posting_pub_insert_channel_view_full_capacity},
            {"posting_pub_insert_channel_view_over_capacity",
             t_pub_derive_posting_pub_insert_channel_view_over_capacity},
            {"posting_pub_insert_unknown_view_empty_input",
             t_pub_derive_posting_pub_insert_unknown_view_empty_input},
            {"posting_pub_insert_unknown_view_full_capacity",
             t_pub_derive_posting_pub_insert_unknown_view_full_capacity},
            {"posting_pub_insert_unknown_view_over_capacity",
             t_pub_derive_posting_pub_insert_unknown_view_over_capacity})
