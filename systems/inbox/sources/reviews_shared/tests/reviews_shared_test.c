#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_shared/reviews_shared.h"

static void t_segment_boundaries(ctest_t *test) {
    static char long_id[129];
    memset(long_id, 'a', sizeof long_id);
    CHECK(test, reviews_shared_segment_ok("a", 1));
    CHECK(test, !reviews_shared_segment_ok("a", 0));
    CHECK(test, !reviews_shared_segment_ok(".", 1));
    CHECK(test, !reviews_shared_segment_ok("..", 2));
    CHECK(test, reviews_shared_segment_ok("a-b_c.d~9", 9));
    CHECK(test, !reviews_shared_segment_ok("a/b", 3));
    CHECK(test, !reviews_shared_segment_ok("a%2Fb", 5));
    CHECK(test, !reviews_shared_segment_ok(long_id, 129));
    CHECK(test, reviews_shared_segment_ok(long_id, 128));
}

static void t_name_id_requires_target_prefix_and_lawful_id(ctest_t *test) {
    char segment[REVIEWS_SHARED_SEGMENT_MAX];
    uint16_t len = 0;
    reviews_shared_target target = {core_str_from_cstr("100001"), core_str_from_cstr("200002")};
    CHECK(test, reviews_shared_name_id(target,
                                       core_str_from_cstr("accounts/100001/locations/200002/reviews/rv-1"),
                                       segment, &len));
    CHECK_EQ_U64(test, len, 4);
    CHECK_EQ_MEM(test, segment, 4, "rv-1", 4);
    CHECK(test, !reviews_shared_name_id(target,
                                        core_str_from_cstr("accounts/9/locations/200002/reviews/rv-1"), segment, &len));
    CHECK(test, !reviews_shared_name_id(target,
                                        core_str_from_cstr("accounts/100001/locations/2/reviews/rv-1"), segment, &len));
    CHECK(test, !reviews_shared_name_id(target,
                                        core_str_from_cstr("accounts/100001/locations/200002/reviews/rv/1"), segment, &len));
}

static void t_star_rating_names(ctest_t *test) {
    uint8_t stars = 0U;
    CHECK(test, reviews_shared_star_rating(core_str_from_cstr("FIVE"), &stars));
    CHECK_EQ_U64(test, stars, 5);
    CHECK(test, reviews_shared_star_rating(core_str_from_cstr("STAR_RATING_UNSPECIFIED"), &stars));
    CHECK_EQ_U64(test, stars, 0);
    CHECK(test, !reviews_shared_star_rating(core_str_from_cstr("SIX"), &stars));
}

CTEST_SUITE("reviews_shared",
            {"segment_boundaries", t_segment_boundaries},
            {"name_id_requires_target_prefix_and_lawful_id",
             t_name_id_requires_target_prefix_and_lawful_id},
            {"star_rating_names", t_star_rating_names})
