#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/club/clubd/clubd_root.h"
#include "apps/club/clubd/media_page.h"
#include "apps/club/clubd/media_script.h"
#include "ctest/ctest.h"

static bool has(mserve_text text, const char *words) {
    size_t len = strlen(words);
    for (size_t place = 0; place + len <= text.len; place++) {
        if (memcmp(text.bytes + place, words, len) == 0) return true;
    }
    return false;
}

static void t_the_whole_page_and_script_are_served(ctest_t *test) {
    CHECK_EQ_U64(test, clubd_root_config.media_page.len, clubd_media_page_len);
    CHECK_EQ_U64(test, clubd_root_config.media_script.len, clubd_media_script_len);
    CHECK(test, clubd_root_config.media_page.bytes == clubd_media_page);
    CHECK(test, clubd_root_config.media_script.bytes == clubd_media_script);
}

static const char *const never[] = {"<style", "style=", "onclick", "http:", "https:", "innerHTML", "eval(", "location.", " download", "blob:"};

static void t_the_page_loads_only_its_own_script(ctest_t *test) {
    CHECK(test, has(clubd_root_config.media_page, "<script src=\"/media/app.js\" defer></script>"));
    for (size_t index = 0; index < sizeof never / sizeof never[0]; index++) {
        CHECK(test, !has(clubd_root_config.media_page, never[index]));
        CHECK(test, !has(clubd_root_config.media_script, never[index]));
    }
}

static const char brands[] = "[\"isom\", \"iso2\", \"iso3\", \"iso4\", \"iso5\", \"iso6\", \"mp41\", \"mp42\", \"avc1\", \"M4V \", "
                             "\"MSNV\", \"3gp4\", \"3gp5\", \"qt  \"]";

static void t_the_script_knows_the_stores_video_brands(ctest_t *test) {
    CHECK(test, has(clubd_root_config.media_script, brands));
}

CTEST_SUITE("clubd_page",
            {"the_whole_page_and_script_are_served", t_the_whole_page_and_script_are_served},
            {"the_page_loads_only_its_own_script", t_the_page_loads_only_its_own_script},
            {"the_script_knows_the_stores_video_brands", t_the_script_knows_the_stores_video_brands})
