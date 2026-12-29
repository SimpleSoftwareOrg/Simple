#ifndef SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_ASK_SRC_KNOWHOW_ASK_GLUE_H
#define SYSTEMS_HOUSE_KNOWHOW_KNOWHOW_ASK_SRC_KNOWHOW_ASK_GLUE_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "lib/view/rows/rows.h"
#include "systems/house/knowhow/knowhow_ask/knowhow_ask.h"
#include "systems/house/shared/house_roles/house_roles.h"

enum { KNOWHOW_ASK_SET_BYTES = sizeof(knowhow_article_set) };

enum { KNOWHOW_ASK_SHAPE_LINE = 1, KNOWHOW_ASK_KEY_TEXT = 1, KNOWHOW_ASK_KEY_NUMBER = 2 };

typedef struct knowhow_ask_facts {
    const house_roles_book *roles;
    const knowhow_book *book;
    const knowhow_text *text;
    const knowhow_receipts *receipts;
} knowhow_ask_facts;

typedef struct knowhow_ask_run {
    const call_request *call;
    const ev_head *head;
    args_reader *reader;
    knowhow_ask_scratch *scratch;
    knowhow_ask_facts facts;
    house_caller caller;
    ev_out *out;
} knowhow_ask_run;

typedef struct knowhow_ask_draft {
    knowhow_article_set event;
    core_str_t parts[KNOWHOW_KEEP_PARTS];
} knowhow_ask_draft;

typedef struct knowhow_ask_shown {
    const knowhow_ask_facts *facts;
    const knowhow_keep_article *article;
    const knowhow_keep_version *version;
    knowhow_keep_parts parts;
    uint32_t offset;
    uint32_t piece;
    knowhow_columns_piece_info target;
    knowhow_ask_scratch *scratch;
    int32_t today;
    house_caller caller;
} knowhow_ask_shown;

typedef struct knowhow_ask_required {
    const knowhow_keep_article *article;
    knowhow_keep_marks wanted;
} knowhow_ask_required;

typedef struct knowhow_ask_note {
    const char *head;
    const char *middle;
    const char *tail;
    uint32_t first;
    uint32_t second;
} knowhow_ask_note;

__attribute__((warn_unused_result)) unsigned char *knowhow_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *knowhow_ask_emit_article_set(ev_out *out, const knowhow_article_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *knowhow_ask_emit_io_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool knowhow_ask_emit_io_blob_close(ev_out *out, const io_blob_close *event);
__attribute__((warn_unused_result)) bool knowhow_ask_emit_body_stored(ev_out *out, const knowhow_body_stored *event);
__attribute__((warn_unused_result)) bool knowhow_ask_emit_version_wanted(ev_out *out, const knowhow_version_wanted *event);
__attribute__((warn_unused_result)) bool knowhow_ask_emit_linked(ev_out *out, const knowhow_linked *event);
__attribute__((warn_unused_result)) bool knowhow_ask_emit_checked(ev_out *out, const knowhow_checked *event);
__attribute__((warn_unused_result)) bool knowhow_ask_emit_archived(ev_out *out, const knowhow_archived *event);
__attribute__((warn_unused_result)) bool knowhow_ask_emit_required_set(ev_out *out, const knowhow_required_set *event);
__attribute__((warn_unused_result)) bool knowhow_ask_emit_read(ev_out *out, const knowhow_read *event);
__attribute__((warn_unused_result)) bool knowhow_ask_emit_readers_set(ev_out *out, const knowhow_readers_set *event);
__attribute__((warn_unused_result)) const house_roles_book *knowhow_ask_read_roles(const ev_view *view);
__attribute__((warn_unused_result)) const knowhow_book *knowhow_ask_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const knowhow_text *knowhow_ask_read_text(const ev_view *view);
__attribute__((warn_unused_result)) const knowhow_receipts *knowhow_ask_read_receipts(const ev_view *view);

void knowhow_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void knowhow_ask_on_io_blob_stored(const ev_view *view, const ev_head *head, const io_blob_stored *event, ev_out *out);
void knowhow_ask_on_version_wanted(const ev_view *view, const ev_head *head, const knowhow_version_wanted *event, ev_out *out);

void knowhow_ask_create(const knowhow_ask_run *run);
void knowhow_ask_update(const knowhow_ask_run *run);
void knowhow_ask_get(const knowhow_ask_run *run);
void knowhow_ask_list(const knowhow_ask_run *run);
void knowhow_ask_search(const knowhow_ask_run *run);
void knowhow_ask_history(const knowhow_ask_run *run);
void knowhow_ask_restore(const knowhow_ask_run *run);
void knowhow_ask_link(const knowhow_ask_run *run);
void knowhow_ask_check(const knowhow_ask_run *run);
void knowhow_ask_archive(const knowhow_ask_run *run);
void knowhow_ask_require(const knowhow_ask_run *run);
void knowhow_ask_require_now(const knowhow_ask_run *run, const knowhow_ask_required *ask);
void knowhow_ask_mark_read(const knowhow_ask_run *run);

void knowhow_ask_reply(ev_out *out, uint64_t conn, const rows_reply *reply);
void knowhow_ask_say(ev_out *out, uint64_t conn, const char *text, uint8_t is_error);
__attribute__((warn_unused_result)) bool knowhow_ask_refused(const knowhow_ask_run *run);
void knowhow_ask_known(const knowhow_ask_run *run, const char *const *names, uint8_t count);
__attribute__((warn_unused_result)) const knowhow_keep_article *knowhow_ask_article(const knowhow_ask_run *run, uint32_t article, uint8_t action);
__attribute__((warn_unused_result)) bool knowhow_ask_allowed(const knowhow_ask_run *run, uint8_t action);
__attribute__((warn_unused_result)) bool knowhow_ask_may_create(const knowhow_ask_run *run, uint8_t access);
__attribute__((warn_unused_result)) bool knowhow_ask_may_see(const knowhow_ask_run *run, const knowhow_keep_article *article);
void knowhow_ask_fail_number(args_reader *reader, const char *head, uint64_t number, const char *rest);
void knowhow_ask_noted(const knowhow_ask_run *run, const knowhow_ask_note *note);

__attribute__((warn_unused_result)) args_rc knowhow_ask_id(args_reader *reader, const char *name, bool required, uint32_t *value);
__attribute__((warn_unused_result)) args_rc knowhow_ask_offset(args_reader *reader, uint32_t *value);
__attribute__((warn_unused_result)) args_rc knowhow_ask_piece(args_reader *reader, uint32_t *value);
__attribute__((warn_unused_result)) bool knowhow_ask_read_draft(const knowhow_ask_run *run, knowhow_ask_draft *draft, bool creating);
__attribute__((warn_unused_result)) bool knowhow_ask_send(const knowhow_ask_run *run, const knowhow_ask_draft *draft);
__attribute__((warn_unused_result)) bool knowhow_ask_room(const knowhow_ask_run *run, uint32_t article, uint32_t total);
__attribute__((warn_unused_result)) bool knowhow_ask_next_version(const knowhow_ask_run *run, const knowhow_keep_article *article, uint32_t *version);

void knowhow_ask_put_name(rows *builder, const house_roles_book *roles, uint32_t person);
void knowhow_ask_put_access(rows *builder, uint8_t access);
void knowhow_ask_put_plain(rows *builder, core_str_t text);
void knowhow_ask_fill_line(rows *builder, const void *subject);
void knowhow_ask_fill_article(rows *builder, const void *subject);
void knowhow_ask_fill_article_row(const knowhow_ask_shown *shown, knowhow_columns_article *row);
void knowhow_ask_fill_article_data(rows *builder, const void *subject);
__attribute__((warn_unused_result)) const char *knowhow_ask_store_state(const knowhow_book *book, const knowhow_keep_version *version, int64_t now_us);
__attribute__((warn_unused_result)) bool knowhow_ask_open(const ev_view *view, const ev_head *head, ev_out *out, knowhow_ask_run *run);
void knowhow_ask_put_required(rows *builder, const house_roles_book *people, const knowhow_keep_marks *marks);
void knowhow_ask_put_about(rows *builder, const knowhow_ask_shown *shown);
__attribute__((warn_unused_result)) bool knowhow_ask_split(const knowhow_keep_version *version, const unsigned char *bytes, uint32_t length,
                                                           knowhow_keep_parts *parts);

#endif
