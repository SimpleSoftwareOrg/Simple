#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"
#include "lib/fmt/jdom/jdom.h"

static bool loopwork_read_verdict(loopwork *work, const loopbook_ticket *ticket, const ports_kfs_t *files, const char *name) {
    looppick_verdict *verdict = &work->verdicts.verdict[work->verdicts.count];
    const json_value_t *root = NULL;
    core_str_t text;
    if (!loopwork_file(work, files, name, &text)) return false;
    if (text.ptr == NULL) return true;
    if (json_parse(&work->arena[LOOPWORK_SMALL], text, NULL, (json_output_t){&root, NULL}) != JSON_OK || json_type(root) != JSON_OBJECT) {
        return loopwork_fail(work, "cannot be read", core_str_from_cstr(name));
    }
    *verdict = (looppick_verdict){0};
    verdict->digest = json_str_or(json_obj_get(root, core_str_from_cstr("digest")), verdict->digest);
    verdict->word = json_str_or(json_obj_get(root, core_str_from_cstr("verdict")), verdict->word);
    verdict->note = json_str_or(json_obj_get(root, core_str_from_cstr("note")), verdict->note);
    verdict->reader = json_str_or(json_obj_get(root, core_str_from_cstr("reader")), verdict->reader);
    verdict->closes = json_bool_or(json_obj_get(root, core_str_from_cstr("closes")), verdict->closes);
    verdict->person = json_bool_or(json_obj_get(root, core_str_from_cstr("person")), verdict->person);
    if (looptext_is(verdict->digest, ticket->digest)) work->verdicts.count++;
    return true;
}

static bool loopwork_read_all(loopwork *work, const loopbook_ticket *ticket, const ports_kfs_t *files, const char *word) {
    char name[PORTS_KFS_NAME_MAX + 1u];
    core_buf_t into;
    uint32_t count = 0;
    bool more = false;
    CORE_BUF_START(&into, name);
    looptext_put(&into, word);
    core_buf_put_str(&into, looptext_cut_bytes(core_str_from_cstr(ticket->digest), LOOPPICK_NAMED));
    core_buf_put_char(&into, '.');
    if (work->verdicts.count == LOOPPICK_VERDICTS) return true;
    if (files->ops->list(files->ctx, core_buf_str(&into),
            (ports_kfs_page_t){work->said, LOOPPICK_VERDICTS - work->verdicts.count, &count, &more}) != PORTS_KFS_OK) {
        return loopwork_fail(work, "cannot list the answers of the readers", (core_str_t){NULL, 0});
    }
    for (uint32_t index = 0; index < count && looptext_begins(core_str_from_cstr(work->said[index].name), core_buf_cstr(&into)); index++) {
        if (!loopwork_read_verdict(work, ticket, files, work->said[index].name)) return false;
    }
    return true;
}

bool loopwork_read_verdicts(loopwork *work, const loopbook_ticket *ticket, const ports_kfs_t *files) {
    loopwork_empty_arena(work, LOOPWORK_SMALL);
    work->verdicts.count = 0;
    if (ticket->digest[0] == '\0') return true;
    if (!loopwork_read_verdict(work, ticket, files, "verdict.json") || !loopwork_read_verdict(work, ticket, files, "verdict-second.json")) return false;
    return loopwork_read_all(work, ticket, files, "no.") && loopwork_read_all(work, ticket, files, "yes.");
}
