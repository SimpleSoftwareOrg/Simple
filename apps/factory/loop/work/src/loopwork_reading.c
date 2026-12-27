#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"

enum { LOOPWORK_READ_SAID = 200, LOOPWORK_ASK_SAID = 300, LOOPWORK_NOTE_BYTES = 2000, LOOPWORK_FILE_MODE = 0644 };

static const char loopwork_judge[] = "it changes a judge: ";

static uint32_t loopwork_readers(const loopwork *work) {
    if (work->change.who == LOOPCHANGE_NOBODY) return 1;
    return work->change.who == LOOPCHANGE_READERS ? 2u : 0u;
}

bool loopwork_open_reading(loopwork *work, int64_t run, ports_kfs_t *files) {
    const loopworld *world = work->world;
    ports_kfs_t folder;
    loopwork_begin_words(work, "");
    core_buf_put_str(&work->words, world->home_path);
    looptext_put(&work->words, "/readings");
    if (!world->ops->open(world->context, core_buf_str(&work->words), &folder)) return loopwork_fail(work, "cannot open", core_buf_str(&work->words));
    core_buf_put_char(&work->words, '/');
    core_buf_put_u64(&work->words, (uint64_t)run);
    return world->ops->open(world->context, core_buf_str(&work->words), files) || loopwork_fail(work, "cannot open", core_buf_str(&work->words));
}

static void loopwork_put_text(json_writer_t *writer, const char *name, core_str_t text) {
    json_w_key(writer, core_str_from_cstr(name));
    json_w_string(writer, text);
}

static void loopwork_put_number(json_writer_t *writer, const char *name, uint64_t number) {
    json_w_key(writer, core_str_from_cstr(name));
    json_w_u64(writer, number);
}

static void loopwork_put_guard(const loopwork *work, json_writer_t *writer) {
    json_w_key(writer, core_str_from_cstr("guard"));
    json_w_begin_array(writer);
    for (uint32_t index = 0; index < work->change.whys; index++) json_w_string(writer, core_str_from_cstr(work->change.why[index]));
    json_w_end_array(writer);
}

static bool loopwork_write_request(const loopwork *work, const loopbook_ticket *ticket, core_buf_t *into) {
    json_writer_t writer;
    (void)json_w_init(&writer, into);
    json_w_begin_object(&writer);
    loopwork_put_number(&writer, "run", (uint64_t)ticket->run);
    loopwork_put_number(&writer, "issue", (uint64_t)ticket->issue);
    loopwork_put_text(&writer, "digest", core_str_from_cstr(work->digest));
    loopwork_put_text(&writer, "base", work->view.base);
    loopwork_put_text(&writer, "patch", work->view.patch);
    loopwork_put_number(&writer, "readers", loopwork_readers(work));
    loopwork_put_guard(work, &writer);
    loopwork_put_number(&writer, "seconds", work->view.seconds);
    loopwork_put_text(&writer, "tokens", work->view.tokens);
    loopwork_put_number(&writer, "try", ticket->tries);
    json_w_end_object(&writer);
    return json_w_done(&writer);
}

static bool loopwork_put_file(loopwork *work, const ports_kfs_t *files, const char *name, core_str_t bytes) {
    if (files->ops->replace(files->ctx, core_str_from_cstr(name), bytes.ptr, bytes.len, LOOPWORK_FILE_MODE) == PORTS_KFS_OK) return true;
    return loopwork_fail(work, "cannot write", core_str_from_cstr(name));
}

static bool loopwork_lay_reading(loopwork *work, const loopbook_ticket *ticket) {
    ports_kfs_t files;
    core_buf_t into;
    if (!loopwork_open_reading(work, ticket->run, &files) || !loopwork_read_issue(work, ticket->issue)) return false;
    if (!loopwork_put_file(work, &files, "patch", (core_str_t){work->patch, work->patch_bytes})) return false;
    (void)core_buf_init(&into, work->line, sizeof work->line);
    loopissue_put_text(&work->issue, &work->conf, &into);
    if (core_buf_overflow(&into)) return loopwork_fail(work, "the issue is too long", (core_str_t){NULL, 0});
    if (!loopwork_put_file(work, &files, "issue.md", core_buf_str(&into))) return false;
    (void)core_buf_init(&into, work->line, sizeof work->line);
    if (!loopwork_write_request(work, ticket, &into)) return loopwork_fail(work, "the request cannot be written", (core_str_t){NULL, 0});
    return loopwork_put_file(work, &files, "request.json", core_buf_str(&into));
}

static void loopwork_put_touched(loopwork *work) {
    looptext_put(&work->words, loopchange_who_name(work->change.who));
    looptext_put(&work->words, " must agree");
    for (uint32_t index = 0; index < work->change.whys; index++) {
        looptext_put(&work->words, "; ");
        looptext_put(&work->words, work->change.why[index]);
    }
}

static void loopwork_name_change(const loopwork *work, loopevent *event) {
    event->text[LOOPEVENT_DIGEST] = core_str_from_cstr(work->digest);
    event->text[LOOPEVENT_TREE] = core_str_from_cstr(work->change.tree);
    event->text[LOOPEVENT_BASE] = work->view.base;
}

static bool loopwork_ask_person(loopwork *work, const loopbook_ticket *ticket) {
    const size_t before = strlen(loopwork_judge);
    core_str_t words;
    loopevent *event;
    loopwork_begin_words(work, loopwork_judge);
    loopwork_put_touched(work);
    words = core_buf_str(&work->words);
    event = loopwork_event(work, LOOPEVENT_ASIDE, ticket);
    event->text[LOOPEVENT_WHY] = looptext_cut(words, before + LOOPWORK_READ_SAID);
    loopwork_name_change(work, event);
    if (!loopwork_tell(work)) return false;
    loopwork_begin_ask(work, "PERSON", ticket);
    looptext_put(&work->asks, " run ");
    core_buf_put_u64(&work->asks, (uint64_t)ticket->run);
    looptext_put(&work->asks, " changes a judge: ");
    core_buf_put_str(&work->asks, looptext_cut(looptext_rest(words, before), LOOPWORK_ASK_SAID));
    return loopwork_ask(work);
}

static bool loopwork_ask_readers(loopwork *work, const loopbook_ticket *ticket) {
    const uint32_t readers = loopwork_readers(work);
    loopevent *event = loopwork_event(work, LOOPEVENT_ASKED_READING, ticket);
    event->number[LOOPEVENT_RUN] = ticket->run;
    event->number[LOOPEVENT_READERS] = readers;
    event->number[LOOPEVENT_SECONDS] = (int64_t)work->view.seconds;
    loopwork_name_change(work, event);
    if (!loopwork_tell(work)) return false;
    loopwork_begin_ask(work, "READ", ticket);
    looptext_put(&work->asks, " run ");
    core_buf_put_u64(&work->asks, (uint64_t)ticket->run);
    looptext_put(&work->asks, " digest ");
    looptext_put(&work->asks, work->digest);
    looptext_put(&work->asks, " (");
    core_buf_put_str(&work->asks, work->view.patch);
    looptext_put(&work->asks, readers == 2u ? ") TWO READERS" : ")");
    return loopwork_ask(work);
}

bool loopwork_ask_reading(loopwork *work, loopbook_ticket *ticket) {
    loopchange_patch patch;
    if (!loopwork_find_patch(work)) return false;
    if (work->digest[0] == '\0') return loopwork_fail(work, "the stored patch is not there", work->view.patch);
    patch = (loopchange_patch){work->view.base, {work->patch, work->patch_bytes}};
    work->change.world = work->world;
    work->change.conf = &work->conf;
    if (!loopchange_look(&work->change, &patch)) return loopwork_fail(work, "the change cannot be looked at", core_str_from_cstr(work->change.trouble));
    if (!loopwork_lay_reading(work, ticket)) return false;
    return loopwork_readers(work) == 0 ? loopwork_ask_person(work, ticket) : loopwork_ask_readers(work, ticket);
}

static bool loopwork_read_verdict(loopwork *work, const ports_kfs_t *files, const char *name) {
    looppick_verdict *verdict = &work->verdicts.verdict[work->verdicts.count];
    const json_value_t *root = NULL;
    core_str_t text;
    if (!loopwork_file(work, files, name, &text)) return false;
    if (text.ptr == NULL) return true;
    if (json_parse(&work->arena[LOOPWORK_SMALL], text, NULL, &root, NULL) != JSON_OK || json_type(root) != JSON_OBJECT) {
        return loopwork_fail(work, "cannot be read", core_str_from_cstr(name));
    }
    *verdict = (looppick_verdict){0};
    (void)json_get_str(json_obj_get(root, core_str_from_cstr("digest")), &verdict->digest);
    (void)json_get_str(json_obj_get(root, core_str_from_cstr("verdict")), &verdict->word);
    (void)json_get_str(json_obj_get(root, core_str_from_cstr("note")), &verdict->note);
    (void)json_get_str(json_obj_get(root, core_str_from_cstr("reader")), &verdict->reader);
    (void)json_get_bool(json_obj_get(root, core_str_from_cstr("closes")), &verdict->closes);
    (void)json_get_bool(json_obj_get(root, core_str_from_cstr("person")), &verdict->person);
    work->verdicts.count++;
    return true;
}

static loopevent *loopwork_answer(loopwork *work, loopevent_what what, const loopbook_ticket *ticket) {
    loopevent *event = loopwork_event(work, what, ticket);
    loopwork_begin_words(work, "");
    for (uint32_t index = 0; index < work->verdicts.count; index++) {
        const looppick_verdict *verdict = &work->verdicts.verdict[index];
        if (index > 0) looptext_put(&work->words, ", ");
        looptext_put(&work->words, verdict->person ? "person " : "reader ");
        core_buf_put_str(&work->words, verdict->reader.len > 0 ? verdict->reader : core_str_from_cstr("without a name"));
    }
    event->text[LOOPEVENT_BY] = core_buf_str(&work->words);
    event->text[LOOPEVENT_DIGEST] = core_str_from_cstr(ticket->digest);
    return event;
}

static bool loopwork_say_yes(loopwork *work, const loopbook_ticket *ticket) {
    bool closes = true;
    for (uint32_t index = 0; index < work->verdicts.count; index++) closes = closes && work->verdicts.verdict[index].closes;
    loopwork_answer(work, LOOPEVENT_YES, ticket)->flag[LOOPEVENT_CLOSES] = loopevent_flag_of(closes);
    return loopwork_tell(work);
}

static bool loopwork_say_no(loopwork *work, const loopbook_ticket *ticket) {
    core_buf_t into;
    (void)core_buf_init(&into, work->patch, sizeof work->patch);
    for (uint32_t index = 0; index < work->verdicts.count; index++) {
        const core_str_t note = work->verdicts.verdict[index].note;
        if (note.len == 0) continue;
        if (core_buf_len(&into) > 0) core_buf_put_char(&into, '\n');
        core_buf_put_str(&into, note);
    }
    loopwork_answer(work, LOOPEVENT_NO, ticket)->text[LOOPEVENT_NOTE] = looptext_cut_bytes(core_buf_str(&into), LOOPWORK_NOTE_BYTES);
    return loopwork_tell(work);
}

static bool loopwork_without_verdict(loopwork *work, loopbook_ticket *ticket) {
    looprules_kind kind;
    if (!loopwork_look_at(work, ticket->run)) return false;
    if (!work->seen) return true;
    kind = loopwork_ending(work);
    if (kind == LOOPRULES_PUBLISHED) return loopwork_at_published(work, ticket);
    if (kind == LOOPRULES_GOOD || kind == LOOPRULES_PUBLISH || kind == LOOPRULES_WORKS) return true;
    return loopwork_aside(work, ticket, core_str_from_cstr("a person said no"), false);
}

bool loopwork_at_reading(loopwork *work, loopbook_ticket *ticket) {
    ports_kfs_t files;
    (void)loopwork_arena(work, LOOPWORK_SMALL);
    work->verdicts.count = 0;
    if (!loopwork_open_reading(work, ticket->run, &files)) return false;
    if (!loopwork_read_verdict(work, &files, "verdict.json") || !loopwork_read_verdict(work, &files, "verdict-second.json")) return false;
    if (work->verdicts.count == 0) return loopwork_without_verdict(work, ticket);
    switch (looppick_verdict_step(ticket, &work->verdicts)) {
        case LOOPPICK_YES: return loopwork_say_yes(work, ticket);
        case LOOPPICK_NO: return loopwork_say_no(work, ticket);
        default: return loopwork_without_verdict(work, ticket);
    }
}
