#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/brief_rows/brief_rows.h"
#include "apps/factory/clone_rows/clone_rows.h"
#include "lib/base/core/parse.h"

const char *const brief_rows_names[BRIEF_ROWS_COUNT] = {"gh-issue", "git-head", "git-rules", "install-brief", "git-guard"};
const char *const brief_rows_gh_environment[BRIEF_ROWS_GH_FIXED] = {
    "LC_ALL=C", "PATH=/usr/bin:/bin", "GH_PROMPT_DISABLED=1", "GH_NO_UPDATE_NOTIFIER=1", "NO_COLOR=1"};
const char *const brief_rows_install_environment[BRIEF_ROWS_INSTALL_ENV] = {"LC_ALL=C", "PATH=/usr/bin:/bin"};

static const char brief_rows_file[] = "brief.md";
static const char brief_rows_home[] = "HOME=";
static const char brief_rows_config[] = "GH_CONFIG_DIR=";
static const char brief_rows_slash[] = "/";
static const char brief_rows_none[] = "";

static const char brief_rows_owner[] = "query=query($number:Int!){repository(owner:\"";
static const char brief_rows_name[] = "\",name:\"";
static const char brief_rows_rest[] =
    "\"){assignableUsers(first:100){nodes{login}}issueOrPullRequest(number:$number){__typename ...on Issue{title body author"
    "Association author{...on User{login}}userContentEdits(last:20){totalCount nodes{editor{...on User{login}}}}labels(firs"
    "t:100){nodes{name}}comments(last:100){totalCount nodes{body createdAt author{...on User{login}}userContentEdits(last:2"
    "0){totalCount nodes{editor{...on User{login}}}}}}}...on PullRequest{title authorAssociation author{...on User{login}}}"
    "}}}";
static const char brief_rows_card_head[] = ".data.repository|[";
static const char brief_rows_card_tail[] =
    "]as$people|[.assignableUsers.nodes[].login]as$inside|.issueOrPullRequest|def named:type==\"string\"and(ascii_downcas"
    "e|IN($people[]));def kept(f):[.userContentEdits.nodes[]?|.editor.login|f]as$by|(.userContentEdits.totalCount//0)==($"
    "by|length)and($by|all);def own:.author.login as$who|kept(.==$who);def marked:(.body|sub(\"^\\\\s+\";\"\")|split(\""
    "\\n\")[0]//\"\")|(test(\"^[^\\\\p{L}]*[<>|]\")|not)and test(\"\\\\((decision|correction|conditions)\\\\)|^[^\\\\p{L}"
    "\\\\p{N}]*(decision|correction|conditions)([^\\\\p{L}\\\\p{N}]|$)\";\"i\");def inside:if($people|length)>0 then(.aut"
    "hor.login|named)and kept(named)else(.author.login|type==\"string\"and IN($inside[]))end;[.comments.nodes[]?|select(."
    "author.login|named)]as$theirs|([$theirs[]|select(marked and own)|\"Comment of \\(.author.login) on \\(.createdAt[:10"
    "]):\\n\\n\\(.body)\"]|reverse|join(\"\\n\\n\"))as$said|{title,body,author_association:(if inside then\"COLLABORATOR"
    "\"elif($people|length)>0 then\"NONE\"else .authorAssociation end),pull_request:(.__typename!=\"Issue\"),labels:[.lab"
    "els.nodes[]?|{name}],decisions:$said[:8192],decisions_more:(($said|length)>8192),decisions_changed:($theirs|any(own|"
    "not)),comments_missing:(($people|length)>0 and .comments.totalCount!=(.comments.nodes|length))}";
static const char brief_rows_quote[] = "\"";
static const char brief_rows_comma[] = ",";

static const procd_template brief_rows_issue[BRIEF_ROWS_ISSUE_TEMPLATES] = {
    {.prefix = "api"}, {.prefix = "graphql"}, {.prefix = "-F"}, {.prefix = "number=", .slot = PROCD_SLOT_UINT},
    {.prefix = "-f"}, {.prefix = NULL}, {.prefix = "--jq"}, {.prefix = NULL}};
static const procd_template brief_rows_head[BRIEF_ROWS_HEAD_TEMPLATES] = {
    {.prefix = "rev-parse"}, {.prefix = "--verify"}, {.prefix = "HEAD"}};
static const procd_template brief_rows_rules[BRIEF_ROWS_RULES_TEMPLATES] = {
    {.prefix = "show"}, {.prefix = "--no-textconv"}, {.suffix = ":AGENTS.md", .slot = PROCD_SLOT_IDENT},
    {.prefix = "4b825dc642cb6eb9a060e54bf8d69288fbee4904"},
    {.suffix = ":.github/factory/brief.md", .slot = PROCD_SLOT_IDENT}};
static const procd_template brief_rows_guard[BRIEF_ROWS_GUARD_TEMPLATES] = {
    {.prefix = "show"}, {.prefix = "--no-textconv"}, {.suffix = ":tools/guard/files.tsv", .slot = PROCD_SLOT_IDENT}};
static const procd_template brief_rows_put[BRIEF_ROWS_PUT_TEMPLATES] = {
    {.prefix = "-m"}, {.prefix = "0444"}, {.slot = PROCD_SLOT_IDENT}, {.prefix = brief_rows_file}};

static bool join(char *into, const char *head, const char *tail, const char *end) {
    size_t head_len = strlen(head);
    size_t tail_len = strlen(tail);
    size_t end_len = strlen(end);
    if (head_len + tail_len + end_len >= BRIEF_ROWS_TEXT_BYTES) return false;
    memcpy(into, head, head_len);
    memcpy(into + head_len, tail, tail_len);
    memcpy(into + head_len + tail_len, end, end_len + 1u);
    return true;
}

static size_t put_part(char *into, size_t used, const char *text, size_t len) {
    if (used + len >= BRIEF_ROWS_QUESTION_BYTES) return BRIEF_ROWS_QUESTION_BYTES;
    memcpy(into + used, text, len);
    into[used + len] = '\0';
    return used + len;
}

static bool ask_about(const char *repository, brief_rows *rows) {
    size_t owner = strcspn(repository, "/");
    const char *name = repository + owner + 1u;
    size_t used = put_part(rows->question, 0, brief_rows_owner, sizeof brief_rows_owner - 1u);
    used = put_part(rows->question, used, repository, owner);
    used = put_part(rows->question, used, brief_rows_name, sizeof brief_rows_name - 1u);
    used = put_part(rows->question, used, name, strlen(name));
    used = put_part(rows->question, used, brief_rows_rest, sizeof brief_rows_rest - 1u);
    memcpy(rows->issue, brief_rows_issue, sizeof rows->issue);
    rows->issue[BRIEF_ROWS_QUESTION].prefix = rows->question;
    return used < BRIEF_ROWS_QUESTION_BYTES;
}

static size_t put_small(char *into, size_t used, const char *text, size_t len) {
    for (size_t place = 0; place < len; place++) {
        char small = core_ascii_lower(text[place]);
        used = put_part(into, used, &small, 1);
    }
    return used;
}

static size_t put_people(char *into, size_t used, const char *people) {
    while (people[0] != 0) {
        size_t len = strcspn(people, brief_rows_comma);
        used = put_part(into, used, brief_rows_quote, 1);
        used = put_small(into, used, people, len);
        used = put_part(into, used, brief_rows_quote, 1);
        people += len;
        if (people[0] == 0) break;
        used = put_part(into, used, people, 1);
        people++;
    }
    return used;
}

static bool keep_card(const char *people, brief_rows *rows) {
    size_t used = put_part(rows->card, 0, brief_rows_card_head, sizeof brief_rows_card_head - 1u);
    if (people != NULL) used = put_people(rows->card, used, people);
    used = put_part(rows->card, used, brief_rows_card_tail, sizeof brief_rows_card_tail - 1u);
    rows->issue[BRIEF_ROWS_CARD].prefix = rows->card;
    return used < BRIEF_ROWS_QUESTION_BYTES;
}

static void gh_row(const brief_rows_spec *spec, brief_rows *rows) {
    for (uint32_t index = 0; index < BRIEF_ROWS_GH_FIXED; index++) rows->environment[index] = brief_rows_gh_environment[index];
    rows->environment[BRIEF_ROWS_GH_FIXED] = rows->home;
    rows->environment[BRIEF_ROWS_GH_FIXED + 1u] = rows->config;
    rows->rows[BRIEF_ROWS_ISSUE] = (procd_program){
        .name = brief_rows_names[BRIEF_ROWS_ISSUE], .path = spec->github, .templates = rows->issue,
        .environment = rows->environment, .template_count = BRIEF_ROWS_ISSUE_TEMPLATES, .env_count = BRIEF_ROWS_GH_ENV};
}

static void git_rows(const brief_rows_spec *spec, brief_rows *rows) {
    rows->rows[BRIEF_ROWS_HEAD] = (procd_program){
        .name = brief_rows_names[BRIEF_ROWS_HEAD], .path = spec->git, .templates = brief_rows_head,
        .environment = clone_rows_environment, .template_count = BRIEF_ROWS_HEAD_TEMPLATES,
        .env_count = CLONE_ROWS_ENV_COUNT};
    rows->rows[BRIEF_ROWS_RULES] = (procd_program){
        .name = brief_rows_names[BRIEF_ROWS_RULES], .path = spec->git, .templates = brief_rows_rules,
        .environment = clone_rows_environment, .template_count = BRIEF_ROWS_RULES_TEMPLATES,
        .env_count = CLONE_ROWS_ENV_COUNT};
    rows->rows[BRIEF_ROWS_GUARD] = (procd_program){
        .name = brief_rows_names[BRIEF_ROWS_GUARD], .path = spec->git, .templates = brief_rows_guard,
        .environment = clone_rows_environment, .template_count = BRIEF_ROWS_GUARD_TEMPLATES,
        .env_count = CLONE_ROWS_ENV_COUNT};
}

static void put_row(const brief_rows_spec *spec, brief_rows *rows) {
    memcpy(rows->put, brief_rows_put, sizeof rows->put);
    rows->put[BRIEF_ROWS_PUT_SOURCE].prefix = rows->blob_prefix;
    rows->rows[BRIEF_ROWS_PUT] = (procd_program){
        .name = brief_rows_names[BRIEF_ROWS_PUT], .path = spec->install, .templates = rows->put,
        .environment = brief_rows_install_environment, .template_count = BRIEF_ROWS_PUT_TEMPLATES,
        .env_count = BRIEF_ROWS_INSTALL_ENV};
}

bool brief_rows_people_ok(const char *people) {
    static const char letters[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-";
    for (uint32_t count = 0; count < BRIEF_ROWS_PEOPLE; count++) {
        size_t len = strspn(people, letters);
        if (len == 0u || len > BRIEF_ROWS_LOGIN_BYTES || people[0] == '-') return false;
        people += len;
        if (people[0] == 0) return true;
        if (people[0] != brief_rows_comma[0]) return false;
        people++;
    }
    return false;
}

static bool no_people(const char *people) {
    return people == NULL || people[0] == 0;
}

bool brief_rows_spec_ok(const brief_rows_spec *spec) {
    if (spec == NULL) return false;
    if (!clone_rows_path_ok(spec->github) || !clone_rows_path_ok(spec->git)) return false;
    if (!clone_rows_path_ok(spec->install) || !clone_rows_path_ok(spec->blobs)) return false;
    if (!clone_rows_repository_ok(spec->repository)) return false;
    if (!no_people(spec->people) && !brief_rows_people_ok(spec->people)) return false;
    return clone_rows_path_ok(spec->home) && clone_rows_path_ok(spec->config);
}

bool brief_rows_build(const brief_rows_spec *spec, brief_rows *rows) {
    if (rows == NULL || !brief_rows_spec_ok(spec)) return false;
    memset(rows, 0, sizeof *rows);
    if (!join(rows->home, brief_rows_home, spec->home, brief_rows_none)) return false;
    if (!join(rows->config, brief_rows_config, spec->config, brief_rows_none)) return false;
    if (!join(rows->blob_prefix, brief_rows_none, spec->blobs, brief_rows_slash)) return false;
    if (!ask_about(spec->repository, rows) || !keep_card(spec->people, rows)) return false;
    gh_row(spec, rows);
    git_rows(spec, rows);
    put_row(spec, rows);
    return true;
}
