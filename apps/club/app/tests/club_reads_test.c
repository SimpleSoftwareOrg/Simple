#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/app/reads_never.h"
#include "apps/club/app/reads_newcomer.h"
#include "apps/club/app/reads_owner.h"
#include "apps/club/app/reads_reader.h"
#include "apps/club/app/reads_removed.h"
#include "apps/club/app/reads_staff.h"
#include "apps/club/app/reads_viewer.h"
#include "apps/club/app/tests/club_reads_answers.h"
#include "apps/club/app/tests/club_reads_log.h"
#include "apps/club/reads/club_reads.h"
#include "ctest/ctest.h"
#include "systems/front/system/front_table.h"
#include "systems/house/cases/catalog/cases_catalog.h"
#include "systems/house/knowhow/catalog/knowhow_catalog.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/inbox/sources/catalog/sources_catalog.h"

enum { PATH_BYTES = 4096, FIRST_BYTES = 256 };

static char kept_text[CLUB_READS_BYTES];
static char made_text[CLUB_READS_BYTES];
static char first_difference[FIRST_BYTES];

static void put(core_buf_t *out, const unsigned char *bytes, size_t len) {
    core_buf_put_str(out, (core_str_t){(const char *)bytes, len});
}

static core_str_t kept_answers(void) {
    core_buf_t out;
    (void)core_buf_init(&out, kept_text, sizeof kept_text);
    put(&out, club_reads_never, club_reads_never_len);
    put(&out, club_reads_owner, club_reads_owner_len);
    put(&out, club_reads_viewer, club_reads_viewer_len);
    put(&out, club_reads_staff, club_reads_staff_len);
    put(&out, club_reads_newcomer, club_reads_newcomer_len);
    put(&out, club_reads_reader, club_reads_reader_len);
    put(&out, club_reads_removed, club_reads_removed_len);
    return core_buf_str(&out);
}

static bool made_answers(core_str_t *answers) {
    core_buf_t out;
    if (!core_buf_init(&out, made_text, sizeof made_text) || !club_reads_log_made()) return false;
    for (uint32_t number = 0; number < CLUB_READS_FILES; number++) {
        if (!club_reads_write(number, &out)) return false;
    }
    *answers = core_buf_str(&out);
    return true;
}

static void say_text(core_str_t text) {
    (void)fwrite(text.ptr, 1, text.len, stderr);
    (void)fputs(": ", stderr);
}

static void keep_first(const club_reads_finding *finding) {
    core_buf_t out;
    if (first_difference[0] != '\0') return;
    (void)core_buf_init(&out, first_difference, sizeof first_difference);
    core_buf_put_str(&out, finding->person);
    core_buf_put_str(&out, core_str_from_cstr(", "));
    core_buf_put_str(&out, finding->call);
    core_buf_put_str(&out, core_str_from_cstr(": "));
    core_buf_put_str(&out, finding->row);
}

static void say(void *context, const club_reads_finding *finding) {
    (void)context;
    keep_first(finding);
    say_text(finding->person);
    say_text(finding->call);
    say_text(core_str_from_cstr(club_reads_say(finding->change)));
    say_text(finding->row);
    (void)fputs("\n", stderr);
}

static bool write_file(const char *directory, uint32_t number) {
    static char text[CLUB_READS_FILE_BYTES];
    static char path[PATH_BYTES];
    core_buf_t out;
    FILE *file;
    bool written;
    int length = snprintf(path, sizeof path, "%s/%s", directory, club_reads_files[number]);
    if (length <= 0 || (size_t)length >= sizeof path || !core_buf_init(&out, text, sizeof text)) return false;
    if (!club_reads_write(number, &out)) return false;
    file = fopen(path, "wb");
    if (file == NULL) return false;
    written = fwrite(text, 1, core_buf_len(&out), file) == core_buf_len(&out);
    return fclose(file) == 0 && written;
}

static bool write_files(const char *directory) {
    if (!club_reads_log_made()) return false;
    for (uint32_t number = 0; number < CLUB_READS_FILES; number++) {
        if (!write_file(directory, number)) return false;
    }
    return true;
}

static void t_the_build_answers_as_the_files_say(ctest_t *test) {
    club_reads_teller teller = {.tell = say, .context = NULL};
    core_str_t made = {0};
    core_str_t kept = kept_answers();
    const char *directory = getenv("CLUB_READS_OUT");
    if (directory != NULL) CHECK(test, write_files(directory));
    CHECK(test, made_answers(&made));
    (void)club_reads_compare(kept, made, &teller);
    CHECK_EQ_STR(test, first_difference, "");
    CHECK(test, core_str_eq(kept, made));
}

static uint32_t reads_not_asked(const declare_tool *tools, uint32_t count) {
    uint32_t missing = 0;
    for (uint32_t index = 0; index < front_table.action_count; index++) {
        const declare_action *action = &front_table.actions[index];
        for (uint32_t tool = 0; tool < count; tool++) {
            bool read = (tools[tool].annotations & DECLARE_READ_ONLY) != 0u;
            if (action->tool == NULL || !read || strcmp(tools[tool].name, action->tool) != 0) continue;
            if (!club_reads_asked(action->family, action->name)) missing++;
        }
    }
    return missing;
}

static void t_every_read_of_cases_and_knowhow_is_asked(ctest_t *test) {
    CHECK_EQ_U64(test, reads_not_asked(cases_rows, CASES_TOOLS), 0);
    CHECK_EQ_U64(test, reads_not_asked(knowhow_rows, KNOWHOW_TOOLS), 0);
    CHECK(test, !club_reads_asked("cases", "open"));
}

static void t_every_read_of_inbox_is_asked(ctest_t *test) {
    CHECK_EQ_U64(test, reads_not_asked(mail_inbox_rows, MAIL_INBOX_TOOLS), 0);
    CHECK_EQ_U64(test, reads_not_asked(sources_submit_rows, SOURCES_SUBMIT_TOOLS), 0);
    CHECK(test, !club_reads_asked("inbox", "reply_draft"));
}

CTEST_SUITE("club_reads",
            {"the_build_answers_as_the_files_say", t_the_build_answers_as_the_files_say},
            {"every_read_of_cases_and_knowhow_is_asked", t_every_read_of_cases_and_knowhow_is_asked},
            {"every_read_of_inbox_is_asked", t_every_read_of_inbox_is_asked})
