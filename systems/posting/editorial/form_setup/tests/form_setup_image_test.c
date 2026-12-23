#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/form_setup/tests/form_setup_bench.h"

static const char PREFIX_REFUSAL[] =
    "Refused: prefix must be up to 160 visible ASCII bytes without ? # or .., ending in / and not starting with /, or a folder"
    " with * for the picture's path and .jpg or .jpeg after it, such as jpeg/*.jpeg; an empty text clears it.\n";

static bool form_image_sent(uint8_t channel, const char *prefix) {
    ev_head head;
    const unsigned char *payload = NULL;
    editorial_image_form_set event;
    size_t bytes = strlen(prefix);
    if (form_setup_bench_count(EDITORIAL_IMAGE_FORM_SET) != 1u) return false;
    if (!form_setup_bench_output(EDITORIAL_IMAGE_FORM_SET, &head, &payload) || head.len != sizeof event + bytes) {
        return false;
    }
    memcpy(&event, payload, sizeof event);
    if (event.channel != channel || event.prefix_bytes != bytes) return false;
    return memcmp(payload + sizeof event, prefix, bytes) == 0;
}

static void form_image_refused(ctest_t *test, const char *args, const char *reply) {
    CHECK_EQ_I64(test, form_setup_bench_submit(args), EVTEST_OK);
    CHECK_EQ_STR(test, form_setup_bench_reply(), reply);
    CHECK(test, form_setup_bench_failed());
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_IMAGE_FORM_SET), 0u);
}

static void t_an_owner_sets_and_clears_a_prefix(ctest_t *test) {
    editorial_setup_audited audit;
    CHECK(test, form_setup_bench_open());
    CHECK_EQ_I64(test, form_setup_bench_submit("{\"kind\":\"image_form\",\"channel\":16,\"prefix\":\"as=jpeg/\"}"),
                 EVTEST_OK);
    CHECK(test, form_image_sent(16u, "as=jpeg/"));
    CHECK_EQ_STR(test, form_setup_bench_reply(),
                 "Calendar pictures of channel 16 go out with the prefix as=jpeg/, except finished JPEGs.\n");
    CHECK(test, form_setup_bench_audit(&audit));
    CHECK_EQ_U64(test, audit.setting_kind, 18u);
    CHECK_EQ_I64(test, form_setup_bench_submit("{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"\"}"), EVTEST_OK);
    CHECK(test, form_image_sent(1u, ""));
    CHECK_EQ_STR(test, form_setup_bench_reply(), "Calendar pictures of channel 1 go out as stored.\n");
}

static void t_a_star_stands_for_the_path_of_the_picture(ctest_t *test) {
    CHECK(test, form_setup_bench_open());
    CHECK_EQ_I64(test, form_setup_bench_submit("{\"kind\":\"image_form\",\"channel\":2,\"prefix\":\"jpeg/*.jpeg\"}"), EVTEST_OK);
    CHECK(test, form_image_sent(2u, "jpeg/*.jpeg"));
    CHECK_EQ_STR(test, form_setup_bench_reply(),
                 "Calendar pictures of channel 2 go out as jpeg/*.jpeg, where * is the picture's path, except finished JPEGs.\n");
}

static void t_every_other_star_is_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"kind\":\"image_form\",\"channel\":2,\"prefix\":\"a*b/\"}",
        "{\"kind\":\"image_form\",\"channel\":2,\"prefix\":\"*.jpeg\"}",
        "{\"kind\":\"image_form\",\"channel\":2,\"prefix\":\"jpeg/*\"}",
        "{\"kind\":\"image_form\",\"channel\":2,\"prefix\":\"jpeg/*/\"}",
        "{\"kind\":\"image_form\",\"channel\":2,\"prefix\":\"jpeg/*.webp\"}",
        "{\"kind\":\"image_form\",\"channel\":2,\"prefix\":\"jpeg/**.jpeg\"}",
    };
    CHECK(test, form_setup_bench_open());
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        form_image_refused(test, cases[index], PREFIX_REFUSAL);
    }
}

static void form_image_long(char *args, size_t prefix_bytes) {
    static const char open[] = "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"";
    memcpy(args, open, sizeof open - 1u);
    memset(args + sizeof open - 1u, 'a', prefix_bytes);
    memcpy(args + sizeof open - 1u + prefix_bytes - 1u, "/\"}", 4u);
}

static void t_the_prefix_holds_160_bytes_and_not_161(ctest_t *test) {
    char args[256] = {0};
    CHECK(test, form_setup_bench_open());
    form_image_long(args, 160u);
    CHECK_EQ_I64(test, form_setup_bench_submit(args), EVTEST_OK);
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_IMAGE_FORM_SET), 1u);
    memset(args, 0, sizeof args);
    form_image_long(args, 161u);
    form_image_refused(test, args, PREFIX_REFUSAL);
}

static void t_a_prefix_that_cannot_stand_in_a_path_is_refused(ctest_t *test) {
    static const char *const cases[] = {
        "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"/a/\"}",
        "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"a\"}",
        "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"a?b/\"}",
        "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"a#/\"}",
        "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"a/../\"}",
        "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"a b/\"}",
        "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":5}",
        "{\"kind\":\"image_form\",\"channel\":1}",
    };
    CHECK(test, form_setup_bench_open());
    for (size_t index = 0u; index < sizeof cases / sizeof cases[0]; index++) {
        form_image_refused(test, cases[index], PREFIX_REFUSAL);
    }
}

static void t_the_channel_and_the_names_are_checked(ctest_t *test) {
    CHECK(test, form_setup_bench_open());
    form_image_refused(test, "{\"kind\":\"image_form\",\"channel\":0,\"prefix\":\"\"}",
                       "Refused: channel must be 1..16.\n");
    form_image_refused(test, "{\"kind\":\"image_form\",\"channel\":17,\"prefix\":\"\"}",
                       "Refused: channel must be 1..16.\n");
    form_image_refused(test, "{\"kind\":\"image_form\",\"prefix\":\"\"}", "Refused: channel must be 1..16.\n");
    form_image_refused(test, "{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"\",\"route_id\":1}",
                       "Refused: image_form takes only channel and prefix.\n");
}

static void t_only_an_owner_sets_a_prefix(ctest_t *test) {
    CHECK(test, form_setup_bench_open());
    CHECK_EQ_I64(test, form_setup_bench_call("{\"kind\":\"image_form\",\"channel\":1,\"prefix\":\"\"}", 2u, 18u),
                 EVTEST_OK);
    CHECK_EQ_STR(test, form_setup_bench_reply(), "Refused: only an active owner may use posting setup actions.\n");
    CHECK_EQ_U64(test, form_setup_bench_count(EDITORIAL_IMAGE_FORM_SET), 0u);
}

CTEST_SUITE("form_setup_image",
            {"an_owner_sets_and_clears_a_prefix", t_an_owner_sets_and_clears_a_prefix},
            {"a_star_stands_for_the_path_of_the_picture", t_a_star_stands_for_the_path_of_the_picture},
            {"every_other_star_is_refused", t_every_other_star_is_refused},
            {"the_prefix_holds_160_bytes_and_not_161", t_the_prefix_holds_160_bytes_and_not_161},
            {"a_prefix_that_cannot_stand_in_a_path_is_refused", t_a_prefix_that_cannot_stand_in_a_path_is_refused},
            {"the_channel_and_the_names_are_checked", t_the_channel_and_the_names_are_checked},
            {"only_an_owner_sets_a_prefix", t_only_an_owner_sets_a_prefix})
