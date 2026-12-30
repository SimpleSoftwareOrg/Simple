#include "apps/factory/publish_rows/publish_rows.h"

#include <string.h>

#include "apps/factory/clone_rows/clone_rows.h"

typedef struct publish_rows_word {
    const char *prefix;
    uint8_t slot;
    uint8_t reserved[7];
} publish_rows_word;

typedef struct publish_rows_text {
    char *into;
    const char *head;
    const char *middle;
    const char *tail;
} publish_rows_text;

const char *const publish_rows_programs[PUBLISH_ROWS_COUNT] = {"git-remote-ref", "git-apply", "git-commit",
                                                               "git-push", "gh-pull-find", "gh-pull-make", "git-diff",
                                                               "git-fetch", "git-fetched"};

static const char publish_rows_empty[] = "";
static const char publish_rows_forge[] = "https://github.com/";
static const char publish_rows_git[] = ".git";
static const char publish_rows_repos[] = "repos/";
static const char publish_rows_pulls[] = "/pulls";
static const char publish_rows_head[] = "head=";
static const char publish_rows_agent[] = ":agent/";
static const char publish_rows_helper[] = "credential.helper=!";
static const char publish_rows_ask[] = " auth git-credential";
static const char publish_rows_slash[] = "/";
static const char publish_rows_home[] = "HOME=";
static const char publish_rows_config[] = "GH_CONFIG_DIR=";
static const char publish_rows_attributes[] = "GIT_ATTR_NOSYSTEM=1";
static const char publish_rows_silent[] = "GH_PROMPT_DISABLED=1";
static const char *const hub_settings[] = {"LC_ALL=C", "PATH=/usr/bin:/bin", publish_rows_silent,
                                           "GH_NO_UPDATE_NOTIFIER=1", "NO_COLOR=1"};

static const publish_rows_word commit_words[] = {
    {.prefix = "-c"}, {.prefix = "user.name=agent"}, {.prefix = "-c"}, {.prefix = "user.email=agent@local"},
    {.prefix = "commit"}, {.prefix = "--quiet"}, {.prefix = "--no-verify"}, {.prefix = "--cleanup=verbatim"},
    {.prefix = "-F"}};
static const publish_rows_word apply_words[] = {
    {.prefix = "apply"}, {.prefix = "--index"}, {.prefix = "--whitespace=nowarn"}};
static const publish_rows_word diff_words[] = {
    {.prefix = "--no-replace-objects"}, {.prefix = "--attr-source=4b825dc642cb6eb9a060e54bf8d69288fbee4904"},
    {.prefix = "diff-tree"}, {.prefix = "-r"}, {.prefix = "-p"}, {.prefix = "--no-ext-diff"}, {.prefix = "--no-textconv"}, {.prefix = "--binary"},
    {.prefix = "--no-renames"}, {.prefix = "--no-color"}, {.prefix = "--full-index"}, {.prefix = "--unified=3"},
    {.prefix = "--inter-hunk-context=0"}, {.prefix = "--diff-algorithm=myers"}, {.prefix = "--indent-heuristic"},
    {.prefix = "--src-prefix=a/"}, {.prefix = "--dst-prefix=b/"}, {.prefix = "--ignore-submodules=none"},
    {.prefix = "", .slot = PROCD_SLOT_IDENT}, {.prefix = "", .slot = PROCD_SLOT_IDENT}, {.prefix = "--"}};
static const publish_rows_word fetched_words[] = {
    {.prefix = "--no-replace-objects"}, {.prefix = "rev-parse"}, {.prefix = "FETCH_HEAD"}, {.prefix = "FETCH_HEAD^@"}};
static const publish_rows_word make_end[] = {{.prefix = "--jq"}, {.prefix = ".number"}};

static bool join(const publish_rows_text *text) {
    size_t head = strlen(text->head);
    size_t middle = strlen(text->middle);
    size_t tail = strlen(text->tail);
    if (head + middle + tail >= PUBLISH_ROWS_TEXT_BYTES) return false;
    memcpy(text->into, text->head, head);
    memcpy(text->into + head, text->middle, middle);
    memcpy(text->into + head + middle, text->tail, tail + 1u);
    return true;
}

static void open_row(publish_rows *rows, uint8_t row, const char *path) {
    rows->rows[row] = (procd_program){.name = publish_rows_programs[row], .path = path, .templates = rows->templates[row],
                                      .environment = clone_rows_environment, .env_count = CLONE_ROWS_ENV_COUNT};
}

static void put_words(publish_rows *rows, uint8_t row, const publish_rows_word *words, size_t count) {
    procd_program *program = &rows->rows[row];
    for (size_t index = 0; index < count && program->template_count < PUBLISH_ROWS_TEMPLATES; index++) {
        rows->templates[row][program->template_count] =
            (procd_template){.prefix = words[index].prefix, .suffix = publish_rows_empty, .slot = words[index].slot,
                             .source = PROCD_FROM_REQUEST};
        program->template_count++;
    }
}

static void put_blob(publish_rows *rows, uint8_t row) {
    const publish_rows_word word = {.prefix = rows->blobs, .slot = PROCD_SLOT_IDENT};
    put_words(rows, row, &word, 1u);
}

static void remote_rows(const publish_rows_spec *spec, publish_rows *rows, const char *url) {
    const publish_rows_word ref[] = {{.prefix = "ls-remote"}, {.prefix = "--heads"}, {.prefix = url},
                                     {.prefix = "refs/heads/agent/", .slot = PROCD_SLOT_IDENT}};
    const publish_rows_word push[] = {{.prefix = "-c"}, {.prefix = "credential.helper="}, {.prefix = "-c"},
                                      {.prefix = rows->helper}, {.prefix = "push"}, {.prefix = "--quiet"},
                                      {.prefix = url}, {.prefix = "HEAD:refs/heads/agent/", .slot = PROCD_SLOT_IDENT}};
    open_row(rows, PUBLISH_ROWS_REF, spec->git);
    put_words(rows, PUBLISH_ROWS_REF, ref, sizeof ref / sizeof ref[0]);
    open_row(rows, PUBLISH_ROWS_PUSH, spec->git);
    put_words(rows, PUBLISH_ROWS_PUSH, push, sizeof push / sizeof push[0]);
    rows->rows[PUBLISH_ROWS_PUSH].environment = rows->push_environment;
    rows->rows[PUBLISH_ROWS_PUSH].env_count = PUBLISH_ROWS_PUSH_ENV;
}

static void there_rows(const publish_rows_spec *spec, publish_rows *rows, const char *url) {
    const publish_rows_word fetch[] = {{.prefix = "fetch"}, {.prefix = "--quiet"}, {.prefix = "--no-tags"},
                                       {.prefix = "--no-recurse-submodules"}, {.prefix = "--no-auto-maintenance"}, {.prefix = url},
                                       {.prefix = "refs/heads/agent/", .slot = PROCD_SLOT_IDENT}};
    open_row(rows, PUBLISH_ROWS_FETCH, spec->git);
    put_words(rows, PUBLISH_ROWS_FETCH, fetch, sizeof fetch / sizeof fetch[0]);
    open_row(rows, PUBLISH_ROWS_FETCHED, spec->git);
    put_words(rows, PUBLISH_ROWS_FETCHED, fetched_words, sizeof fetched_words / sizeof fetched_words[0]);
}

static void local_rows(const publish_rows_spec *spec, publish_rows *rows) {
    open_row(rows, PUBLISH_ROWS_APPLY, spec->git);
    put_words(rows, PUBLISH_ROWS_APPLY, apply_words, sizeof apply_words / sizeof apply_words[0]);
    put_blob(rows, PUBLISH_ROWS_APPLY);
    open_row(rows, PUBLISH_ROWS_COMMIT, spec->git);
    put_words(rows, PUBLISH_ROWS_COMMIT, commit_words, sizeof commit_words / sizeof commit_words[0]);
    put_blob(rows, PUBLISH_ROWS_COMMIT);
    open_row(rows, PUBLISH_ROWS_DIFF, spec->git);
    put_words(rows, PUBLISH_ROWS_DIFF, diff_words, sizeof diff_words / sizeof diff_words[0]);
    rows->rows[PUBLISH_ROWS_DIFF].environment = rows->diff_environment;
    rows->rows[PUBLISH_ROWS_DIFF].env_count = PUBLISH_ROWS_DIFF_ENV;
}

static void hub_rows(const publish_rows_spec *spec, publish_rows *rows) {
    const publish_rows_word find_words[] = {
        {.prefix = "api"}, {.prefix = "--method"}, {.prefix = "GET"}, {.prefix = rows->pulls},
        {.prefix = "-f"}, {.prefix = "state=all"}, {.prefix = "-f"}, {.prefix = rows->branch, .slot = PROCD_SLOT_IDENT},
        {.prefix = "--jq"}, {.prefix = ".[0].number // 0"}};
    const publish_rows_word make_words[] = {
        {.prefix = "api"}, {.prefix = "--method"}, {.prefix = "POST"}, {.prefix = rows->pulls}, {.prefix = "--input"}};
    open_row(rows, PUBLISH_ROWS_FIND, spec->hub);
    put_words(rows, PUBLISH_ROWS_FIND, find_words, sizeof find_words / sizeof find_words[0]);
    open_row(rows, PUBLISH_ROWS_MAKE, spec->hub);
    put_words(rows, PUBLISH_ROWS_MAKE, make_words, sizeof make_words / sizeof make_words[0]);
    put_blob(rows, PUBLISH_ROWS_MAKE);
    put_words(rows, PUBLISH_ROWS_MAKE, make_end, sizeof make_end / sizeof make_end[0]);
    for (uint8_t row = PUBLISH_ROWS_FIND; row <= PUBLISH_ROWS_MAKE; row++) {
        rows->rows[row].environment = rows->hub_environment;
        rows->rows[row].env_count = PUBLISH_ROWS_GH_ENV;
    }
}

enum { PUSH_HOME = CLONE_ROWS_ENV_COUNT, PUSH_CONFIG, PUSH_SILENT };

enum { HUB_HOME = sizeof hub_settings / sizeof hub_settings[0], HUB_CONFIG, HUB_COUNT };

_Static_assert(HUB_COUNT == PUBLISH_ROWS_GH_ENV, "a place for every setting");

static void environments(publish_rows *rows) {
    memcpy(rows->push_environment, clone_rows_environment, sizeof clone_rows_environment);
    rows->push_environment[PUSH_HOME] = rows->home;
    rows->push_environment[PUSH_CONFIG] = rows->config;
    rows->push_environment[PUSH_SILENT] = publish_rows_silent;
    memcpy(rows->diff_environment, clone_rows_environment, sizeof clone_rows_environment);
    rows->diff_environment[CLONE_ROWS_ENV_COUNT] = publish_rows_attributes;
    memcpy(rows->hub_environment, hub_settings, sizeof hub_settings);
    rows->hub_environment[HUB_HOME] = rows->home;
    rows->hub_environment[HUB_CONFIG] = rows->config;
}

static bool texts(const publish_rows_spec *spec, publish_rows *rows) {
    const publish_rows_text blobs = {rows->blobs, spec->blobs, publish_rows_slash, publish_rows_empty};
    const publish_rows_text helper = {rows->helper, publish_rows_helper, spec->hub, publish_rows_ask};
    const publish_rows_text home = {rows->home, publish_rows_home, spec->home, publish_rows_empty};
    const publish_rows_text config = {rows->config, publish_rows_config, spec->config, publish_rows_empty};
    return join(&blobs) && join(&helper) && join(&home) && join(&config);
}

static bool addresses(const publish_rows_spec *spec, publish_rows *rows) {
    const publish_rows_text url = {rows->url, publish_rows_forge, spec->repository, publish_rows_git};
    const publish_rows_text pulls = {rows->pulls, publish_rows_repos, spec->repository, publish_rows_pulls};
    const publish_rows_text branch = {rows->branch, publish_rows_head, spec->repository, publish_rows_empty};
    char *slash;
    if (!join(&url) || !join(&pulls) || !join(&branch)) return false;
    slash = strchr(rows->branch, '/');
    if (slash == NULL || PUBLISH_ROWS_TEXT_BYTES - strlen(rows->branch) < sizeof publish_rows_agent) return false;
    memcpy(slash, publish_rows_agent, sizeof publish_rows_agent);
    return true;
}

static bool spec_ok(const publish_rows_spec *spec) {
    if (spec == NULL || !clone_rows_path_ok(spec->git) || !clone_rows_path_ok(spec->hub)) return false;
    if (!clone_rows_path_ok(spec->blobs) || !clone_rows_path_ok(spec->home)) return false;
    if (!clone_rows_repository_ok(spec->repository)) return false;
    return clone_rows_path_ok(spec->config) && (spec->bare == NULL || clone_rows_path_ok(spec->bare));
}

bool publish_rows_build(const publish_rows_spec *spec, publish_rows *rows) {
    if (rows == NULL) return false;
    memset(rows, 0, sizeof *rows);
    if (!spec_ok(spec) || !texts(spec, rows) || !addresses(spec, rows)) {
        memset(rows, 0, sizeof *rows);
        return false;
    }
    environments(rows);
    remote_rows(spec, rows, spec->bare == NULL ? rows->url : spec->bare);
    there_rows(spec, rows, spec->bare == NULL ? rows->url : spec->bare);
    local_rows(spec, rows);
    hub_rows(spec, rows);
    return true;
}
