#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_picture_ask/posting_picture_ask.h"

typedef struct ask_date_row {
    int64_t utc_s;
    const char *text;
} ask_date_row;

static const ask_date_row ask_date_rows[] = {
    {0, "Thu, 01 Jan 1970 00:00:00 GMT"},
    {1781877384, "Fri, 19 Jun 2026 13:56:24 GMT"},
    {951782400, "Tue, 29 Feb 2000 00:00:00 GMT"},
    {4102444799, "Thu, 31 Dec 2099 23:59:59 GMT"},
};

static const ask_date_row ask_date_months[] = {
    {1799385073, "Fri, 08 Jan 2027 05:11:13 GMT"},
    {1802686946, "Mon, 15 Feb 2027 10:22:26 GMT"},
    {1805729619, "Mon, 22 Mar 2027 15:33:39 GMT"},
    {1806612292, "Thu, 01 Apr 2027 20:44:52 GMT"},
    {1809741305, "Sat, 08 May 2027 01:55:05 GMT"},
    {1813039578, "Tue, 15 Jun 2027 06:06:18 GMT"},
    {1816255051, "Thu, 22 Jul 2027 11:17:31 GMT"},
    {1817137724, "Sun, 01 Aug 2027 16:28:44 GMT"},
    {1820439597, "Wed, 08 Sep 2027 21:39:57 GMT"},
    {1823568610, "Fri, 15 Oct 2027 02:50:10 GMT"},
    {1826866883, "Mon, 22 Nov 2027 07:01:23 GMT"},
    {1827663156, "Wed, 01 Dec 2027 12:12:36 GMT"},
    {1830921073, "Sat, 08 Jan 2028 05:11:13 GMT"},
    {1834222946, "Tue, 15 Feb 2028 10:22:26 GMT"},
    {1837352019, "Wed, 22 Mar 2028 15:33:39 GMT"},
    {1838234692, "Sat, 01 Apr 2028 20:44:52 GMT"},
    {1841363705, "Mon, 08 May 2028 01:55:05 GMT"},
    {1844661978, "Thu, 15 Jun 2028 06:06:18 GMT"},
    {1847877451, "Sat, 22 Jul 2028 11:17:31 GMT"},
    {1848760124, "Tue, 01 Aug 2028 16:28:44 GMT"},
    {1852061997, "Fri, 08 Sep 2028 21:39:57 GMT"},
    {1855191010, "Sun, 15 Oct 2028 02:50:10 GMT"},
    {1858489283, "Wed, 22 Nov 2028 07:01:23 GMT"},
    {1859285556, "Fri, 01 Dec 2028 12:12:36 GMT"},
};

static void ask_date_check(ctest_t *test, const ask_date_row *rows, size_t count) {
    for (size_t index = 0; index < count; index++) {
        char out[POSTING_PICTURE_ASK_DATE_BYTES + 1] = {0};
        CHECK(test, posting_picture_ask_date(rows[index].utc_s, out));
        CHECK_EQ_STR(test, out, rows[index].text);
    }
}

static void t_picture_ask_date_known_moments(ctest_t *test) {
    ask_date_check(test, ask_date_rows, sizeof ask_date_rows / sizeof ask_date_rows[0]);
}

static void t_picture_ask_date_every_month(ctest_t *test) {
    ask_date_check(test, ask_date_months, sizeof ask_date_months / sizeof ask_date_months[0]);
}

static void t_picture_ask_date_has_no_closing_zero(ctest_t *test) {
    char out[POSTING_PICTURE_ASK_DATE_BYTES + 1];
    memset(out, 'x', sizeof out);
    CHECK(test, posting_picture_ask_date(0, out));
    CHECK(test, out[POSTING_PICTURE_ASK_DATE_BYTES] == 'x');
}

static void t_picture_ask_date_refuses_outside_the_range(ctest_t *test) {
    static const int64_t refused[] = {-1, 4102444800, INT64_MIN, INT64_MAX};
    char clean[POSTING_PICTURE_ASK_DATE_BYTES];
    memset(clean, 'x', sizeof clean);
    for (size_t index = 0; index < sizeof refused / sizeof refused[0]; index++) {
        char out[POSTING_PICTURE_ASK_DATE_BYTES];
        memset(out, 'x', sizeof out);
        CHECK(test, !posting_picture_ask_date(refused[index], out));
        CHECK(test, memcmp(out, clean, sizeof out) == 0);
    }
}

CTEST_SUITE("posting_picture_ask_date",
            {"known_moments", t_picture_ask_date_known_moments},
            {"every_month", t_picture_ask_date_every_month},
            {"has_no_closing_zero", t_picture_ask_date_has_no_closing_zero},
            {"refuses_outside_the_range", t_picture_ask_date_refuses_outside_the_range})
