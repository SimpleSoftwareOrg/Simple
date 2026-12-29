#ifndef LIB_DS_DOCSBOOK_SRC_DOCS_INNER_H
#define LIB_DS_DOCSBOOK_SRC_DOCS_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/ds/docsbook/docsbook.h"

enum { DOCS_NO_PLACE = INT32_MAX };

__attribute__((warn_unused_result)) uint32_t docs_room(uint32_t limit, uint32_t most);
__attribute__((warn_unused_result)) bool docs_has_place(const docs_book *book);
__attribute__((warn_unused_result)) uint32_t docs_place(const docs_book *book, uint32_t document);
__attribute__((warn_unused_result)) uint32_t docs_take_place(docs_book *book, uint32_t document);
void docs_free_place(docs_book *book, uint32_t document);
void docs_renew_reason(docs_book *book, uint32_t document);

__attribute__((warn_unused_result)) docs_work docs_work_of(const docs_item *item, uint32_t number);
__attribute__((warn_unused_result)) bool docs_work_is_there(const docs_work *work);
__attribute__((warn_unused_result)) bool docs_same_item(const docs_item *left, const docs_item *right);
__attribute__((warn_unused_result)) bool docs_same_digest(const uint8_t left[DOCS_DIGEST_BYTES], const uint8_t right[DOCS_DIGEST_BYTES]);
__attribute__((warn_unused_result)) bool docs_same_text(ev_bytes left, ev_bytes right);
__attribute__((warn_unused_result)) int64_t docs_known_time(int64_t time_us);
__attribute__((warn_unused_result)) bool docs_needs_a_place(const docs_book *book, uint32_t named);
__attribute__((warn_unused_result)) bool docs_has_stayed(int64_t since_us, int64_t now_us);

__attribute__((warn_unused_result)) uint32_t docs_find_link(const docs_book *book, const docs_linked *event);
__attribute__((warn_unused_result)) bool docs_has_target_room(const docs_book *book, const docs_linked *event);
void docs_add_link(docs_book *book, const docs_record *record);
void docs_drop_link(docs_book *book, uint32_t place);

__attribute__((warn_unused_result)) bool docs_paper_makes(const docs_paper_agreed *paper, uint8_t kind);
__attribute__((warn_unused_result)) const docs_paper_row *docs_open_paper(const docs_book *book, uint64_t number);
void docs_end_paper(docs_book *book, uint64_t number);
void docs_end_pages(docs_book *book, const uint8_t digest[DOCS_DIGEST_BYTES]);
void docs_take_doubt_away(docs_sheet *sheet);
__attribute__((warn_unused_result)) docs_answer docs_check_text(const docs_book *book, const docs_version_set *event);
__attribute__((warn_unused_result)) bool docs_came_before(const docs_book *book, const docs_paper_agreed *paper);
__attribute__((warn_unused_result)) bool docs_is_older_answer(const docs_book *book, const docs_paper_agreed *paper);
__attribute__((warn_unused_result)) bool docs_owner_answer_waits(const docs_book *book, const docs_opened *event);
void docs_answered_by(docs_book *book, const docs_paper_agreed *paper, uint32_t document);

__attribute__((warn_unused_result)) docs_answer docs_check_opened(const docs_book *book, const docs_record *wish);
__attribute__((warn_unused_result)) docs_answer docs_check_version_set(const docs_book *book, const docs_record *wish);
__attribute__((warn_unused_result)) docs_answer docs_check_state_set(const docs_book *book, const docs_record *wish);
__attribute__((warn_unused_result)) docs_answer docs_check_changed(const docs_book *book, const docs_record *wish);
__attribute__((warn_unused_result)) docs_answer docs_check_linked(const docs_book *book, const docs_record *wish);
__attribute__((warn_unused_result)) docs_answer docs_check_checked(const docs_book *book, const docs_record *wish);
__attribute__((warn_unused_result)) docs_answer docs_check_doubted(const docs_book *book, const docs_record *wish);
__attribute__((warn_unused_result)) docs_answer docs_check_left(const docs_book *book, const docs_record *wish);
__attribute__((warn_unused_result)) docs_answer docs_check_paper_agreed(const docs_book *book, const docs_record *wish);
__attribute__((warn_unused_result)) docs_answer docs_check_paper_waits(const docs_book *book, const docs_record *wish);
__attribute__((warn_unused_result)) docs_answer docs_check_folders_landed(const docs_book *book, const docs_record *wish);
__attribute__((warn_unused_result)) docs_answer docs_check_refused(const docs_book *book, const docs_record *wish);
__attribute__((warn_unused_result)) docs_answer docs_check_version_wanted(const docs_book *book, const docs_record *wish);

void docs_fold_opened(docs_book *book, const docs_record *record);
void docs_fold_version_set(docs_book *book, const docs_record *record);
void docs_fold_state_set(docs_book *book, const docs_record *record);
void docs_fold_changed(docs_book *book, const docs_record *record);
void docs_fold_linked(docs_book *book, const docs_record *record);
void docs_fold_checked(docs_book *book, const docs_record *record);
void docs_fold_doubted(docs_book *book, const docs_record *record);
void docs_fold_left(docs_book *book, const docs_record *record);
void docs_fold_paper_agreed(docs_book *book, const docs_record *record);
void docs_fold_paper_waits(docs_book *book, const docs_record *record);
void docs_fold_item_closed(docs_book *book, const docs_record *record);
void docs_fold_folders_landed(docs_book *book, const docs_record *record);
void docs_fold_refused(docs_book *book, const docs_record *record);

#endif
