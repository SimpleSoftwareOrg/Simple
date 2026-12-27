#include <stddef.h>
#include <string.h>

#include "apps/factory/loop/issue/src/loopissue_parts.h"
#include "apps/factory/loop/read/looptext.h"

static const char *const loopissue_done_lines[] = {"## Done when", "Done when:", "**Done when**", "**Done when:**", "**Done when**:"};

static core_str_t loopissue_without_end(core_str_t line) {
    while (line.len > 0 && core_str_trim((core_str_t){line.ptr + line.len - 1u, 1}).len == 0) line.len--;
    return line;
}

static bool loopissue_item(core_str_t line) {
    if (looptext_begins(line, "- [ ] ") && line.len > strlen("- [ ] ")) return true;
    return looptext_begins(line, "- ") && line.len > strlen("- ") && !looptext_begins(line, "- [");
}

static bool loopissue_find_done(core_str_t *body, bool *heading) {
    core_str_t line;
    while (looptext_line(body, &line)) {
        line = loopissue_without_end(line);
        *heading = looptext_is(line, loopissue_done_lines[0]);
        for (size_t index = 0; index < sizeof loopissue_done_lines / sizeof loopissue_done_lines[0]; index++) {
            if (looptext_is(line, loopissue_done_lines[index])) return true;
        }
    }
    return false;
}

bool loopissue_has_done_list(core_str_t body) {
    bool heading = false;
    bool listed = false;
    core_str_t line;
    if (!loopissue_find_done(&body, &heading)) return false;
    while (looptext_line(&body, &line) && !looptext_begins(line, "#")) {
        line = loopissue_without_end(line);
        if (loopissue_item(line)) return true;
        if (line.len == 0 && listed && !heading) return false;
        listed = listed || line.len > 0;
    }
    return false;
}

static loopissue_fit loopissue_say(loopissue_fit fit, const char *words, core_buf_t *why) {
    looptext_put(why, words);
    return fit;
}

static bool loopissue_labelled(const loopissue *issue, core_str_t small) {
    for (uint32_t index = 0; index < issue->labels; index++) {
        if (looptext_same_blind(issue->label[index], small)) return true;
    }
    return false;
}

static bool loopissue_never(const loopissue *issue, const loopconf_words *words, core_buf_t *why) {
    for (uint32_t index = 0; index < words->count; index++) {
        if (!loopissue_labelled(issue, words->word[index])) continue;
        looptext_put(why, "it has the label ");
        core_buf_put_str(why, words->word[index]);
        return true;
    }
    return false;
}

loopissue_fit loopissue_judge(const loopissue *issue, const loopconf *conf, bool ours, core_buf_t *why) {
    if (!looptext_is(issue->state, "OPEN")) return loopissue_say(LOOPISSUE_NEVER, "it is closed", why);
    if (!loopconf_has(&conf->authors, issue->author)) return loopissue_say(LOOPISSUE_NEVER, "written by somebody else", why);
    if (!ours && loopissue_labelled(issue, core_str_from_cstr("in progress"))) return loopissue_say(LOOPISSUE_LATER, "another session works on it", why);
    if (loopissue_never(issue, &conf->never_labels, why)) return LOOPISSUE_NEVER;
    if (!loopissue_has_done_list(issue->body)) return loopissue_say(LOOPISSUE_NEVER, "no Done-when list", why);
    if (loopissue_wanted_judge(issue->body, &conf->judges)) {
        return loopissue_say(LOOPISSUE_NEVER, "it asks for a change of a judge", why);
    }
    return LOOPISSUE_FITS;
}
