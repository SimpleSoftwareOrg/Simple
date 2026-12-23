#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "apps/factory/disk/disk_tag.h"
#include "ctest/ctest.h"

static const unsigned char tag_sig_exact[] = "Signature: 8a477f597d28d172789f06886806bc55";
static const unsigned char tag_sig_longer[] = "Signature: 8a477f597d28d172789f06886806bc55\nextra text";
static const unsigned char tag_sig_short[] = "Signature: 8a477f597d28d172789f06886806bc5";
static const unsigned char tag_sig_spaced[] = " Signature: 8a477f597d28d172789f06886806bc55";
static const unsigned char tag_sig_lower[] = "signature: 8a477f597d28d172789f06886806bc55";
static const unsigned char tag_sig_wrong_end[] = "Signature: 8a477f597d28d172789f06886806bc54";
static const unsigned char tag_sig_other[] = "Some completely different file header value here";

static void t_signature_matches_exact_43_bytes(ctest_t *test) {
    CHECK(test, disk_tag_is_signature(tag_sig_exact, DISK_TAG_SIG_LEN));
    CHECK(test, disk_tag_is_signature(tag_sig_longer, sizeof tag_sig_longer - 1u));
}

static void t_signature_rejects_short_bad_and_shifted(ctest_t *test) {
    CHECK(test, !disk_tag_is_signature(NULL, DISK_TAG_SIG_LEN));
    CHECK(test, !disk_tag_is_signature(tag_sig_exact, 0u));
    CHECK(test, !disk_tag_is_signature(tag_sig_short, DISK_TAG_SIG_LEN - 1u));
    CHECK(test, !disk_tag_is_signature(tag_sig_exact, DISK_TAG_SIG_LEN - 1u));
    CHECK(test, !disk_tag_is_signature(tag_sig_spaced, sizeof tag_sig_spaced - 1u));
    CHECK(test, !disk_tag_is_signature(tag_sig_lower, DISK_TAG_SIG_LEN));
    CHECK(test, !disk_tag_is_signature(tag_sig_wrong_end, DISK_TAG_SIG_LEN));
    CHECK(test, !disk_tag_is_signature(tag_sig_other, sizeof tag_sig_other - 1u));
}

static void t_tag_last_after_two_closed_levels(ctest_t *test) {
    disk_tag_frame_t root;
    disk_tag_frame_t mid;
    disk_tag_frame_t inner;
    disk_tag_frame_t side;
    disk_tag_init(&root, 100u);
    disk_tag_add(&root, 200u);
    disk_tag_init(&mid, 300u);
    disk_tag_init(&inner, 400u);
    disk_tag_add(&inner, 500u);
    disk_tag_mark(&inner);
    disk_tag_fold(&mid, &inner);
    disk_tag_add(&mid, 600u);
    disk_tag_fold(&root, &mid);
    disk_tag_init(&side, 700u);
    disk_tag_add(&side, 800u);
    disk_tag_fold(&root, &side);
    CHECK_EQ_U64(test, root.bytes, 3600u);
    CHECK_EQ_U64(test, root.rebuild, 900u);
    disk_tag_mark(&root);
    CHECK(test, root.tagged);
    CHECK_EQ_U64(test, root.bytes, 3600u);
    CHECK_EQ_U64(test, root.rebuild, 3600u);
}

static void t_nested_tags_and_early_fold(ctest_t *test) {
    disk_tag_frame_t root;
    disk_tag_frame_t mid;
    disk_tag_frame_t inner;
    disk_tag_init(&root, 100u);
    disk_tag_mark(&root);
    disk_tag_add(&root, 200u);
    disk_tag_init(&mid, 300u);
    disk_tag_init(&inner, 400u);
    disk_tag_add(&inner, 500u);
    disk_tag_mark(&inner);
    disk_tag_fold(&mid, &inner);
    disk_tag_add(&mid, 600u);
    disk_tag_fold(&root, &mid);
    CHECK_EQ_U64(test, root.bytes, 2100u);
    CHECK_EQ_U64(test, root.rebuild, 2100u);
    disk_tag_init(&root, 10u);
    disk_tag_init(&mid, 20u);
    disk_tag_init(&inner, 30u);
    disk_tag_mark(&inner);
    disk_tag_add(&inner, 40u);
    disk_tag_fold(&mid, &inner);
    disk_tag_add(&mid, 50u);
    disk_tag_fold(&root, &mid);
    CHECK_EQ_U64(test, root.bytes, 150u);
    CHECK_EQ_U64(test, root.rebuild, 70u);
}

static void t_saturation_keeps_rebuild_at_most_bytes(ctest_t *test) {
    disk_tag_frame_t parent;
    disk_tag_frame_t child;
    disk_tag_init(&parent, UINT64_MAX - 10u);
    disk_tag_init(&child, 50u);
    disk_tag_mark(&child);
    disk_tag_fold(&parent, &child);
    CHECK_EQ_U64(test, parent.bytes, UINT64_MAX);
    CHECK_EQ_U64(test, parent.rebuild, 50u);
    CHECK(test, parent.rebuild <= parent.bytes);
    disk_tag_mark(&parent);
    CHECK_EQ_U64(test, parent.rebuild, UINT64_MAX);
    disk_tag_add(&parent, 100u);
    CHECK_EQ_U64(test, parent.bytes, UINT64_MAX);
    CHECK_EQ_U64(test, parent.rebuild, UINT64_MAX);
}

CTEST_SUITE("disk_tag",
            {"signature_matches_exact_43_bytes", t_signature_matches_exact_43_bytes},
            {"signature_rejects_short_bad_and_shifted", t_signature_rejects_short_bad_and_shifted},
            {"tag_last_after_two_closed_levels", t_tag_last_after_two_closed_levels},
            {"nested_tags_and_early_fold", t_nested_tags_and_early_fold},
            {"saturation_keeps_rebuild_at_most_bytes", t_saturation_keeps_rebuild_at_most_bytes})
