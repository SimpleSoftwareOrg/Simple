#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/desk/loopdesk.h"

enum { LOOPWORK_GITHUB_SECONDS = 45 };

static const char loopwork_own_comments[] = ".author.login as $who | .comments |= map(select(.author.login == $who))";

void loopwork_github(loopwork *work, const char *words) {
    loopcommand_begin(&work->command, work->conf.text[LOOPCONF_GH], LOOPWORK_GITHUB_SECONDS);
    loopcommand_add_words(&work->command, words);
}

bool loopwork_call(loopwork *work) {
    loopworld_answer *answer = &work->answer;
    core_buf_t step;
    char text[LOOPBOOK_ID_BYTES];
    (void)core_buf_init(&step, text, sizeof text);
    looptext_put(&step, "gh ");
    looptext_put(&step, work->command.word[1]);
    if (!loopcommand_run(work->world, &work->command, answer)) return loopwork_fail(work, core_buf_cstr(&step), answer->err);
    if (answer->code != 0) return loopwork_fail(work, core_buf_cstr(&step), core_str_trim(answer->err));
    return true;
}

static bool loopwork_unread(loopwork *work, const char *what) {
    return loopwork_fail(work, "the answer of GitHub cannot be read", core_str_from_cstr(what));
}

static void loopwork_add_repo(loopwork *work) {
    loopcommand_add_words(&work->command, "-R");
    loopcommand_add(&work->command, work->conf.text[LOOPCONF_REPO]);
}

bool loopwork_read_issue(loopwork *work, int64_t issue) {
    loopwork_github(work, "issue view");
    loopcommand_add_number(&work->command, "", issue);
    loopwork_add_repo(work);
    loopcommand_add_words(&work->command, "--json number,state,labels,author,title,body,comments --jq");
    loopcommand_add(&work->command, core_str_from_cstr(loopwork_own_comments));
    if (!loopwork_call(work)) {
        work->unreadable = work->answer.cut;
        return false;
    }
    work->unreadable = !loopgithub_read_issue(loopwork_arena(work, LOOPWORK_ISSUE), work->answer.out, &work->issue) || work->issue.number != issue;
    return !work->unreadable || loopwork_unread(work, "issue");
}

bool loopwork_read_pulls(loopwork *work) {
    if (work->pulls_known) return true;
    loopwork_github(work, "pr list");
    loopwork_add_repo(work);
    loopcommand_add_words(&work->command, "--state open --limit 100 --json number,isDraft,body,files");
    if (!loopwork_call(work)) return false;
    (void)core_arena_reset_to(&work->large, 0);
    if (!loopgithub_read_pulls(&work->large, work->answer.out, &work->pulls)) return loopwork_unread(work, "pull requests");
    work->pulls_known = true;
    loopwork_compare_pulls(work);
    return true;
}

bool loopwork_read_pull(loopwork *work, int64_t pull) {
    core_str_t owner;
    core_str_t name;
    if (!core_str_split_once(work->conf.text[LOOPCONF_REPO], core_str_from_cstr("/"), &owner, &name)) return loopwork_unread(work, "repo");
    loopwork_github(work, "api graphql -f");
    loopcommand_add(&work->command, core_str_from_cstr(loopgithub_pull_query));
    loopcommand_add_words(&work->command, "-F");
    loopcommand_add_pair(&work->command, core_str_from_cstr("o="), owner);
    loopcommand_add_words(&work->command, "-F");
    loopcommand_add_pair(&work->command, core_str_from_cstr("r="), name);
    loopcommand_add_words(&work->command, "-F");
    loopcommand_add_number(&work->command, "n=", pull);
    if (!loopwork_call(work)) return false;
    return loopgithub_read_pull(loopwork_arena(work, LOOPWORK_PULL), work->answer.out, work->conf.text[LOOPCONF_REQUIRED], &work->pull)
           || loopwork_unread(work, "pull request");
}

bool loopwork_mark(loopwork *work, loopbook_ticket *ticket, bool marked) {
    if (ticket->ours == marked) return true;
    if (marked && !ticket->labels && !loopwork_tell_plain(work, LOOPEVENT_LABELS, ticket)) return false;
    loopwork_github(work, "issue edit");
    loopcommand_add_number(&work->command, "", ticket->issue);
    loopwork_add_repo(work);
    loopcommand_add_words(&work->command, marked ? "--add-label" : "--remove-label");
    loopcommand_add(&work->command, work->conf.text[LOOPCONF_LABEL]);
    if (!loopwork_call(work)) return false;
    loopwork_event(work, LOOPEVENT_LABELLED, ticket)->flag[LOOPEVENT_ON] = loopevent_flag_of(marked);
    return loopwork_tell(work);
}

static bool loopwork_deploy(loopwork *work, core_str_t *conclusion) {
    *conclusion = (core_str_t){NULL, 0};
    if (work->conf.deploy.len == 0) return true;
    loopwork_github(work, "run list");
    loopwork_add_repo(work);
    loopcommand_add_words(&work->command, "--workflow");
    loopcommand_add(&work->command, work->conf.deploy);
    loopcommand_add_words(&work->command, "--branch main --event push --status completed --limit 1 --json conclusion");
    if (!loopwork_call(work)) return false;
    return loopgithub_read_deploy(loopwork_arena(work, LOOPWORK_SMALL), work->answer.out, conclusion) || loopwork_unread(work, "deploy");
}

bool loopwork_may_land(loopwork *work) {
    core_buf_t local;
    core_str_t deploy;
    char text[LOOPBOOK_ID_BYTES];
    (void)core_buf_init(&local, text, sizeof text);
    if (!work->world->ops->local(work->world->context, "%Y-%m-%dT%H:%M", &local)) {
        return loopwork_fail(work, "waits to land", core_str_from_cstr("the hour is not known"));
    }
    if (!loopwork_deploy(work, &deploy)) return false;
    loopwork_begin_words(work, "");
    if (looppick_may_land(&work->conf, core_buf_str(&local), deploy, &work->words)) return true;
    work->quiet = looptext_begins(core_buf_str(&work->words), "nothing lands from");
    return loopwork_fail(work, "waits to land", core_buf_str(&work->words));
}
