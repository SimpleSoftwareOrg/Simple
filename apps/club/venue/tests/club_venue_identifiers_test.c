#include <string.h>

#include "apps/club/venue/club_venue.h"
#include "ctest/ctest.h"

static void t_the_list_names_the_six_numbers_and_nothing_else(ctest_t *test) {
    static const char *const names[] = {"GBP_ACCOUNT_ID", "GBP_LOCATION_ID", "GMB_ACCOUNT_ID",
                                        "GMB_LOCATION_ID", "FACEBOOK_PAGE_ID", "IG_USER_ID"};
    CHECK_EQ_U64(test, CLUB_IDENTIFIERS, sizeof names / sizeof names[0]);
    for (size_t index = 0; index < CLUB_IDENTIFIERS; index++) CHECK_EQ_STR(test, club_identifiers[index], names[index]);
}

static void t_no_name_on_the_list_is_the_name_of_a_secret(ctest_t *test) {
    static const char *const words[] = {"TOKEN", "SECRET", "KEY", "CLIENT", "PASS", "CODE", "SESSION"};
    for (size_t index = 0; index < CLUB_IDENTIFIERS; index++) {
        for (size_t word = 0; word < sizeof words / sizeof words[0]; word++) {
            CHECK(test, strstr(club_identifiers[index], words[word]) == NULL);
        }
    }
}

CTEST_SUITE("club_venue_identifiers",
            {"the_list_names_the_six_numbers_and_nothing_else", t_the_list_names_the_six_numbers_and_nothing_else},
            {"no_name_on_the_list_is_the_name_of_a_secret", t_no_name_on_the_list_is_the_name_of_a_secret})
