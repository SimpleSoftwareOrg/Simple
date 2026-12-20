#include <stddef.h>

#include "ctest/ctest.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/mail/catalog/mail_lock.h"

static void t_mail_layout_holds(ctest_t *test) {
    evcat_report report;
    CHECK_EQ_I64(test, evcat_check(&mail_catalog, &report), EVCAT_OK);
    CHECK_EQ_U64(test, report.entry, EVCAT_NO_INDEX);
}

static void t_mail_lock_matches(ctest_t *test) {
    evcat_lock_report report;
    evcat_lock_rc result = evcat_lock_check(&mail_catalog, mail_lock, mail_lock_len, &report);
    CHECK_EQ_STR(test, report.expected, "");
    CHECK_EQ_I64(test, result, EVCAT_LOCK_OK);
}

static void t_mail_lock_is_stale_when_entry_removed(ctest_t *test) {
    evcat_lock_report report;
    ev_catalog shorter = mail_catalog;
    shorter.entry_count = 13;
    CHECK_EQ_I64(test, evcat_lock_check(&shorter, mail_lock, mail_lock_len, &report),
                 EVCAT_LOCK_ENTRY_REMOVED);
}

CTEST_SUITE("mail_lock",
            {"mail_layout_holds", t_mail_layout_holds},
            {"mail_lock_matches", t_mail_lock_matches},
            {"mail_lock_is_stale_when_entry_removed", t_mail_lock_is_stale_when_entry_removed})
