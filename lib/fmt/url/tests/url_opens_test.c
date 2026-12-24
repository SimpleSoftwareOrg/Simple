#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/url/url.h"

static char opens_long[HTTP_MAX_URL + 2];

static bool opens_it(const char *url) {
    return http_url_opens(core_str_from_cstr(url));
}

static void opens_none(ctest_t *test, const char *const *urls) {
    for (uint32_t index = 0; urls[index] != NULL; index++) CHECK_EQ_STR(test, opens_it(urls[index]) ? urls[index] : "", "");
}

static void opens_all(ctest_t *test, const char *const *urls) {
    for (uint32_t index = 0; urls[index] != NULL; index++) CHECK_EQ_STR(test, opens_it(urls[index]) ? "" : urls[index], "");
}

static void t_a_name_before_the_host_is_refused(ctest_t *test) {
    static const char *const wrong[] = {"https://name@d.example", "https://name@d.example/x", "https://user:password@d.example/", "https://@d.example/",
                                        "https://good.example@d.example/", "https://good.example:443@d.example/", "https://name@d.example?x",
                                        "https://name@d.example#x", NULL};
    opens_none(test, wrong);
}

static void t_an_encoded_name_before_the_host_is_refused(ctest_t *test) {
    static const char *const wrong[] = {"https://name%40d.example/", "https://name%2540d.example/", "https://user%3apassword%40d.example/",
                                        "https://d%2eexample/", NULL};
    opens_none(test, wrong);
}

static void t_a_backslash_or_a_control_byte_is_refused_everywhere(ctest_t *test) {
    static const char *const wrong[] = {"https://good.example\\@d.example/", "https://d.example\\x", "https:\\\\d.example/", "https://d\t.example/",
                                        "https://d\n.example/", "https://d\x7F.example/", "https://d.example/a\\b", "https://d.example/a b",
                                        "https://d\xC3\xA9.example/", NULL};
    opens_none(test, wrong);
}

static void t_a_sign_behind_the_host_is_an_ordinary_one(ctest_t *test) {
    static const char *const good[] = {"https://d.example/@name", "https://d.example/x?mail=a@b.example", "https://d.example?to=a@b.example",
                                       "https://d.example#@name", "https://d.example/%40name", "https://d.example:8443/@name", NULL};
    opens_all(test, good);
}

static void t_the_scheme_is_https_in_small_letters(ctest_t *test) {
    static const char *const wrong[] = {"HTTPS://d.example/", "Https://d.example/", "HTTPS://name@d.example/", "http://d.example/", "https:/d.example/",
                                        "https:d.example", "//d.example/", " https://d.example/", "javascript:alert(1)", "", "https://", "https:///", NULL};
    opens_none(test, wrong);
    CHECK(test, opens_it("https://d.example") && opens_it("https://D.Example/"));
    CHECK(test, !http_url_opens((core_str_t){0}));
}

static void t_the_host_and_its_port_are_sound(ctest_t *test) {
    static const char *const wrong[] = {"https://d..example/", "https://-d.example/", "https://d.example:0/", "https://d.example:65536/", "https://d.example:/",
                                        "https://[::1]/", "https://0x7f.0.0.1/", "https://?x", "https://#x", NULL};
    opens_none(test, wrong);
    CHECK(test, opens_it("https://d.example:65535"));
}

static void t_an_address_of_8192_bytes_is_the_longest(ctest_t *test) {
    memset(opens_long, 'a', sizeof opens_long - 1);
    memcpy(opens_long, "https://d.example/", 18);
    CHECK(test, http_url_opens((core_str_t){opens_long, 8192}));
    CHECK(test, !http_url_opens((core_str_t){opens_long, 8193}));
}

CTEST_SUITE("url_opens", {"a_name_before_the_host_is_refused", t_a_name_before_the_host_is_refused},
            {"an_encoded_name_before_the_host_is_refused", t_an_encoded_name_before_the_host_is_refused},
            {"a_backslash_or_a_control_byte_is_refused_everywhere", t_a_backslash_or_a_control_byte_is_refused_everywhere},
            {"a_sign_behind_the_host_is_an_ordinary_one", t_a_sign_behind_the_host_is_an_ordinary_one},
            {"the_scheme_is_https_in_small_letters", t_the_scheme_is_https_in_small_letters},
            {"the_host_and_its_port_are_sound", t_the_host_and_its_port_are_sound},
            {"an_address_of_8192_bytes_is_the_longest", t_an_address_of_8192_bytes_is_the_longest})
