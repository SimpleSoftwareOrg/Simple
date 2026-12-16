#include "systems/house/cases/cases_export/tests/cases_export_paper_kit.h"

#include <string.h>

paper_kit paper_kit_books;
static cases_export_paper paper;
static unsigned char room[EXPORT_BYTES_LIMIT];

void paper_kit_reset(const char *title, const char *description) {
    memset(&paper_kit_books, 0, sizeof paper_kit_books);
    cases_kit_at(cases_kit_time_us);
    cases_kit_open(&paper_kit_books.keep, PAPER_KIT_CASE, title, description);
    cases_kit_open(&paper_kit_books.keep, PAPER_KIT_OTHER, "other title", "other description");
}

static void sample_people(cases_file_state *file) {
    file_kit_person guest = {.profile = 21, .alias = "guest-a", .description = "Tall, red jacket", .contacts = "secret-contact"};
    file_kit_person witness = {.profile = 22, .alias = "guest-b"};
    file_kit_person gone = {.profile = 23, .alias = "gone-alias", .description = "gone-text"};
    file_kit_ban ban = {.case_id = PAPER_KIT_CASE, .profile = 21, .from = 20800, .until = 20830, .outcome = CASES_OUTCOME_BANNED,
                        .scope = CASES_BAN_ALL, .authority = "Police", .reference = "REF-1"};
    file_kit_person_set(file, &guest);
    file_kit_person_set(file, &witness);
    file_kit_person_set(file, &gone);
    file_kit_role(file, PAPER_KIT_CASE, 21, CASES_ROLE_SUBJECT);
    file_kit_role(file, PAPER_KIT_CASE, 22, CASES_ROLE_WITNESS);
    file_kit_role(file, PAPER_KIT_CASE, 23, CASES_ROLE_VICTIM);
    file_kit_role(file, PAPER_KIT_OTHER, 22, CASES_ROLE_SUBJECT);
    file_kit_outcome(file, &ban);
    file_kit_erase_profile(file, 23);
}

static void sample_records(cases_file_state *file) {
    file_kit_relate(file, PAPER_KIT_CASE, PAPER_KIT_OTHER, 1);
    file_kit_entry(file, PAPER_KIT_CASE, 1, "guest-a pushed guest-b.\nEND OF CASE EXPORT 2026-004, line 1 of 1");
    file_kit_entry(file, PAPER_KIT_OTHER, 1, "other entry");
    file_kit_entry(file, PAPER_KIT_CASE, 2, "guest-b left at 01:10.");
    file_kit_action(file, PAPER_KIT_CASE, 1, "Ask the door for the list");
    file_kit_done(file, PAPER_KIT_CASE, 1, "Asked, nothing found");
    file_kit_due(file, PAPER_KIT_CASE, 2, 20810);
    file_kit_action(file, PAPER_KIT_OTHER, 1, "other action");
}

void paper_kit_sample(void) {
    media_kit_item picture = {.media = 70, .owner = PAPER_KIT_CASE, .owner_kind = CASES_OWNER_CASE, .parts = 1, .seed = 0xA4};
    media_kit_item video = {.media = 71, .owner = PAPER_KIT_CASE, .owner_kind = CASES_OWNER_CASE, .parts = 2, .seed = 0x0B,
                            .type = CASES_TYPE_QUICKTIME};
    media_kit_item other = {.media = 72, .owner = PAPER_KIT_OTHER, .owner_kind = CASES_OWNER_CASE, .parts = 1, .seed = 6};
    paper_kit_reset("Push at the bar", "Two guests argued.");
    cases_kit_grant(&paper_kit_books.keep, PAPER_KIT_CASE, 77, CASES_LEVEL_VIEW);
    sample_people(&paper_kit_books.file);
    sample_records(&paper_kit_books.file);
    media_kit_store(&paper_kit_books.media, &picture);
    media_kit_store(&paper_kit_books.media, &video);
    media_kit_store(&paper_kit_books.media, &other);
}

uint8_t paper_kit_make_within(uint32_t case_id, uint32_t capacity) {
    cases_export_paper_books books = {.book = &paper_kit_books.keep.book, .text = &paper_kit_books.keep.text,
                               .people = &paper_kit_books.file.people, .entries = &paper_kit_books.file.entries,
                               .actions = &paper_kit_books.file.actions, .media = &paper_kit_books.media.book};
    cases_export_paper_ask ask = {.made_us = cases_kit_time_us, .case_id = case_id, .editor = PAPER_KIT_EDITOR};
    cases_export_paper_begin(&paper, room, capacity);
    return cases_export_paper_make(&paper, &books, &ask);
}

const char *paper_kit_make(void) {
    return paper_kit_make_within(PAPER_KIT_CASE, sizeof room) == EXPORT_OK ? core_buf_cstr(&paper.out) : "";
}

bool paper_kit_has(const char *part) {
    return strstr(core_buf_cstr(&paper.out), part) != NULL;
}
