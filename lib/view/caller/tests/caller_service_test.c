#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/caller/caller.h"
#include "lib/view/caller/tests/kit.h"

static bool service(uint8_t mode, uint8_t verdict, uint8_t identity) {
    caller_check check = kit_check(mode, verdict, identity);
    return caller_is_service(&check);
}

static void t_only_a_verified_service_identity_is_a_service(ctest_t *test) {
    CHECK(test, service(KIT_MODE_ENFORCE, KIT_OK, KIT_IDENTITY_READER));
    CHECK(test, service(KIT_MODE_ENFORCE, KIT_OK, KIT_IDENTITY_OTHER));
    CHECK(test, service(KIT_MODE_ENFORCE, KIT_OK, HTTP_IDENTITY_DESK));
    CHECK(test, service(KIT_MODE_ENFORCE, KIT_OK, HTTP_IDENTITY_INBOX));
    CHECK(test, !service(KIT_MODE_ENFORCE, KIT_OK, KIT_IDENTITY_NONE));
    CHECK(test, !service(KIT_MODE_ENFORCE, KIT_OK, KIT_IDENTITY_EMAIL));
    CHECK(test, !service(KIT_MODE_ENFORCE, KIT_OK, HTTP_IDENTITY_MAX + 1));
}

static void t_non_ok_service_verdicts_are_not_services(ctest_t *test) {
    for (uint8_t verdict = KIT_ARG; verdict < KIT_VERDICTS; verdict++) {
        CHECK(test, !service(KIT_MODE_ENFORCE, verdict, KIT_IDENTITY_READER));
        CHECK(test, !service(KIT_MODE_ENFORCE, verdict, HTTP_IDENTITY_DESK));
        CHECK(test, !service(KIT_MODE_ENFORCE, verdict, HTTP_IDENTITY_INBOX));
    }
}

static void t_a_logged_caller_is_never_a_service(ctest_t *test) {
    CHECK(test, !service(KIT_MODE_LOG, KIT_OK, KIT_IDENTITY_READER));
    CHECK(test, !service(KIT_MODE_LOG, KIT_OK, KIT_IDENTITY_OTHER));
    CHECK(test, !service(KIT_MODE_LOG, KIT_OK, HTTP_IDENTITY_DESK));
    CHECK(test, !service(KIT_MODE_LOG, KIT_OK, HTTP_IDENTITY_INBOX));
    CHECK(test, !service(0, KIT_OK, KIT_IDENTITY_READER));
    CHECK(test, !service(0, KIT_OK, HTTP_IDENTITY_DESK));
    CHECK(test, !service(0, KIT_OK, HTTP_IDENTITY_INBOX));
}

static void t_an_unchecked_caller_is_never_a_service(ctest_t *test) {
    caller_check check = kit_check(KIT_MODE_ENFORCE, KIT_OK, KIT_IDENTITY_READER);
    CHECK(test, !caller_is_service(NULL));
    check.present = 0;
    CHECK(test, !caller_is_service(&check));
    check.present = 1;
    check.checked = 0;
    CHECK(test, !caller_is_service(&check));
    memset(&check, 0, sizeof check);
    CHECK(test, !caller_is_service(&check));
}

CTEST_SUITE("caller_service", {"only_a_verified_service_identity_is_a_service", t_only_a_verified_service_identity_is_a_service},
            {"non_ok_service_verdicts_are_not_services", t_non_ok_service_verdicts_are_not_services},
            {"a_logged_caller_is_never_a_service", t_a_logged_caller_is_never_a_service},
            {"an_unchecked_caller_is_never_a_service", t_an_unchecked_caller_is_never_a_service})
