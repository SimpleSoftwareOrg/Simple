#ifndef LIB_DS_DOCSBOOK_TESTS_DOCSBOOK_KIT_H
#define LIB_DS_DOCSBOOK_TESTS_DOCSBOOK_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/docsbook/docsbook.h"

enum { DOCSBOOK_PROJECT = 3, DOCSBOOK_PERSON = 2, DOCSBOOK_TEXT_BYTES = 900, DOCSBOOK_FIRST_DAY = 100 };

docs_book *docsbook_open(uint32_t documents);
docs_book *docsbook_reopen(uint32_t documents);
docs_book *docsbook_now(void);
docs_book *docsbook_second(void);
void docsbook_day(int64_t day);
int64_t docsbook_time(int64_t day);
uint64_t docsbook_number(void);

docs_record docsbook_record(const ev_entry *entry, const void *event, const char *text);
docs_answer docsbook_ask(const ev_entry *entry, const void *event, const char *text);
docs_answer docsbook_put(const ev_entry *entry, const void *event, const char *text);

void docsbook_digest(uint8_t digest[DOCS_DIGEST_BYTES], uint64_t text);
docs_opened docsbook_opened(uint8_t kind, uint8_t author_kind, const char *title);
docs_version_set docsbook_version(uint32_t document, uint8_t author_kind, uint64_t text);
docs_state_set docsbook_state(uint32_t document, uint8_t state, uint8_t author_kind);
docs_linked docsbook_folder(uint32_t document, uint8_t made_by, const char *folder);
docs_paper_agreed docsbook_paper(uint8_t kind, uint64_t item, uint64_t settled, const char *title);
docs_paper_agreed docsbook_answer(uint64_t ask, uint64_t settled, uint8_t how, uint8_t author_kind);
docs_folders_landed docsbook_landed(uint32_t commit, uint16_t folders, uint16_t folders_bytes);

uint32_t docsbook_write(uint8_t kind, uint8_t author_kind, const char *title);
docs_answer docsbook_set(uint32_t document, uint8_t state, uint8_t author_kind);
docs_answer docsbook_replace(uint32_t document, uint32_t by_document, uint8_t author_kind);
docs_answer docsbook_wait(uint8_t why);
docs_answer docsbook_take(uint64_t agreed);
docs_answer docsbook_hand_over(const docs_paper_agreed *paper, const char *title);
docs_answer docsbook_close(uint64_t item);
docs_answer docsbook_leave(uint32_t document, bool early);

#endif
