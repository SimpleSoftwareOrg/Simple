#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/brief_rows/brief_rows.h"
#include "apps/factory/clone_rows/clone_rows.h"

const char *const brief_rows_names[BRIEF_ROWS_COUNT] = {"gh-issue", "git-head", "git-rules", "install-brief"};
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
    "\"){assignableUsers(first:100){nodes{login}}"
    "issueOrPullRequest(number:$number){__typename ...on Issue{title body authorAssociation author{...on User{login}}"
    "labels(first:100){nodes{name}}}...on PullRequest{title authorAssociation author{...on User{login}}}}}}";
static const char brief_rows_card[] =
    ".data.repository|[.assignableUsers.nodes[].login]as$inside|.issueOrPullRequest|{title,body,"
    "author_association:(if .author.login|type==\"string\"and IN($inside[])then\"COLLABORATOR\"else .authorAssociation end),"
    "pull_request:(.__typename!=\"Issue\"),labels:[.labels.nodes[]?|{name}]}";

static const procd_template brief_rows_issue[BRIEF_ROWS_ISSUE_TEMPLATES] = {
    {.prefix = "api"}, {.prefix = "graphql"}, {.prefix = "-F"}, {.prefix = "number=", .slot = PROCD_SLOT_UINT},
    {.prefix = "-f"}, {.prefix = NULL}, {.prefix = "--jq"}, {.prefix = brief_rows_card}};
static const procd_template brief_rows_head[BRIEF_ROWS_HEAD_TEMPLATES] = {
    {.prefix = "rev-parse"}, {.prefix = "--verify"}, {.prefix = "HEAD"}};
static const procd_template brief_rows_rules[BRIEF_ROWS_RULES_TEMPLATES] = {
    {.prefix = "show"}, {.prefix = "--no-textconv"}, {.suffix = ":AGENTS.md", .slot = PROCD_SLOT_IDENT},
    {.prefix = "4b825dc642cb6eb9a060e54bf8d69288fbee4904"},
    {.suffix = ":.github/factory/brief.md", .slot = PROCD_SLOT_IDENT}};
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
}

static void put_row(const brief_rows_spec *spec, brief_rows *rows) {
    memcpy(rows->put, brief_rows_put, sizeof rows->put);
    rows->put[BRIEF_ROWS_PUT_SOURCE].prefix = rows->blob_prefix;
    rows->rows[BRIEF_ROWS_PUT] = (procd_program){
        .name = brief_rows_names[BRIEF_ROWS_PUT], .path = spec->install, .templates = rows->put,
        .environment = brief_rows_install_environment, .template_count = BRIEF_ROWS_PUT_TEMPLATES,
        .env_count = BRIEF_ROWS_INSTALL_ENV};
}

bool brief_rows_spec_ok(const brief_rows_spec *spec) {
    if (spec == NULL) return false;
    if (!clone_rows_path_ok(spec->github) || !clone_rows_path_ok(spec->git)) return false;
    if (!clone_rows_path_ok(spec->install) || !clone_rows_path_ok(spec->blobs)) return false;
    if (!clone_rows_repository_ok(spec->repository)) return false;
    return clone_rows_path_ok(spec->home) && clone_rows_path_ok(spec->config);
}

bool brief_rows_build(const brief_rows_spec *spec, brief_rows *rows) {
    if (rows == NULL || !brief_rows_spec_ok(spec)) return false;
    memset(rows, 0, sizeof *rows);
    if (!join(rows->home, brief_rows_home, spec->home, brief_rows_none)) return false;
    if (!join(rows->config, brief_rows_config, spec->config, brief_rows_none)) return false;
    if (!join(rows->blob_prefix, brief_rows_none, spec->blobs, brief_rows_slash)) return false;
    if (!ask_about(spec->repository, rows)) return false;
    gh_row(spec, rows);
    git_rows(spec, rows);
    put_row(spec, rows);
    return true;
}
