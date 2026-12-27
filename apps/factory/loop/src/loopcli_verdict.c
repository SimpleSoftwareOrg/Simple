#include "apps/factory/loop/src/loopcli_verdict.h"

#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "lib/fmt/jdom/jdom.h"
#include "lib/fmt/jw/jw.h"

enum { LOOPCLI_NEEDS = 3, LOOPCLI_NOTE_MOST = 2000, LOOPCLI_VERDICT_MODE = 0644 };

typedef struct loopcli_verdict_words {
    core_str_t run;
    core_str_t digest;
    core_str_t word;
    core_str_t reader;
    const char *file;
    bool closes;
    bool second;
    bool person;
    bool named;
} loopcli_verdict_words;

static bool loopcli_take_name(const loopcli_words *more, uint32_t *index, loopcli_verdict_words *said) {
    const bool person = strcmp(more->word[*index], "--person") == 0;
    if (!person && strcmp(more->word[*index], "--reader") != 0) return false;
    said->person = person;
    said->reader = (core_str_t){NULL, 0};
    said->named = true;
    if (*index + 1u == more->count) return true;
    *index += 1u;
    said->reader = core_str_from_cstr(more->word[*index]);
    return true;
}

static bool loopcli_read_words(const loopcli_words *more, loopcli_verdict_words *said) {
    uint64_t run = 0;
    core_str_t text;
    *said = (loopcli_verdict_words){0};
    if (more->count < LOOPCLI_NEEDS) return false;
    said->run = core_str_from_cstr(more->word[0]);
    said->digest = core_str_from_cstr(more->word[1]);
    said->word = core_str_from_cstr(more->word[2]);
    for (uint32_t index = LOOPCLI_NEEDS; index < more->count; index++) {
        const char *word = more->word[index];
        if (loopcli_take_name(more, &index, said)) continue;
        if (strcmp(word, "--closes") == 0) said->closes = true;
        else if (strcmp(word, "--second") == 0) said->second = true;
        else if (said->file == NULL) said->file = word;
    }
    text = said->run;
    return looptext_take_number(&text, &run) && text.len == 0;
}

static bool loopcli_open_reading(const loopcli *cli, core_str_t run, ports_kfs_t *files) {
    loopwork *work = cli->work;
    core_buf_t path;
    (void)core_buf_init(&path, work->words_text, sizeof work->words_text);
    core_buf_put_str(&path, cli->world->home_path);
    looptext_put(&path, "/readings/");
    core_buf_put_str(&path, run);
    return cli->world->ops->open(cli->world->context, core_buf_str(&path), files);
}

static bool loopcli_is_asked(const loopcli *cli, const ports_kfs_t *files, core_str_t digest) {
    loopwork *work = cli->work;
    const json_value_t *root = NULL;
    core_str_t asked;
    size_t length = 0;
    if (files->ops->read_all(files->ctx, core_str_from_cstr("request.json"), work->line, sizeof work->line, &length) != PORTS_KFS_OK) return false;
    if (json_parse(&work->arena[LOOPWORK_SMALL], (core_str_t){work->line, length}, NULL, &root, NULL) != JSON_OK) return false;
    return json_get_str(json_obj_get(root, core_str_from_cstr("digest")), &asked) && asked.len > 0 && core_str_eq(asked, digest);
}

static void loopcli_put(json_writer_t *writer, const char *name, core_str_t text) {
    json_w_key(writer, core_str_from_cstr(name));
    json_w_string(writer, text);
}

static void loopcli_put_verdict(json_writer_t *writer, const loopcli_verdict_words *said, core_str_t note) {
    json_w_begin_object(writer);
    loopcli_put(writer, "digest", said->digest);
    loopcli_put(writer, "verdict", said->word);
    json_w_key(writer, core_str_from_cstr("closes"));
    json_w_bool(writer, said->closes);
    if (said->named) loopcli_put(writer, "reader", said->reader);
    if (said->person) {
        json_w_key(writer, core_str_from_cstr("person"));
        json_w_bool(writer, true);
    }
    loopcli_put(writer, "note", note);
    json_w_end_object(writer);
}

static bool loopcli_write_verdict(const loopcli *cli, const ports_kfs_t *files, const loopcli_verdict_words *said, core_str_t note) {
    json_writer_t writer;
    core_buf_t into;
    core_str_t text;
    const core_str_t name = core_str_from_cstr(said->second ? "verdict-second.json" : "verdict.json");
    (void)core_buf_init(&into, cli->work->patch, sizeof cli->work->patch);
    (void)json_w_init(&writer, &into);
    loopcli_put_verdict(&writer, said, note);
    text = core_buf_str(&into);
    if (!json_w_done(&writer)) return false;
    return files->ops->replace(files->ctx, name, text.ptr, text.len, LOOPCLI_VERDICT_MODE) == PORTS_KFS_OK;
}

static bool loopcli_say(const char **trouble, const char *words) {
    *trouble = words;
    return false;
}

static bool loopcli_gave_the_other(const loopcli *cli, const ports_kfs_t *files, const loopcli_verdict_words *said) {
    loopwork *work = cli->work;
    const core_str_t name = core_str_from_cstr(said->second ? "verdict.json" : "verdict-second.json");
    const json_value_t *root = NULL;
    core_str_t reader;
    size_t length = 0;
    if (files->ops->read_all(files->ctx, name, work->line, sizeof work->line, &length) != PORTS_KFS_OK) return false;
    if (json_parse(&work->arena[LOOPWORK_SMALL], (core_str_t){work->line, length}, NULL, &root, NULL) != JSON_OK) return false;
    return json_get_str(json_obj_get(root, core_str_from_cstr("reader")), &reader) && core_str_eq(reader, said->reader);
}

static bool loopcli_check_reader(const loopcli *cli, const ports_kfs_t *files, const loopcli_verdict_words *said, const char **trouble) {
    if (!said->named && looptext_is(said->word, "no")) return true;
    if (!looptext_is_name(said->reader)) {
        return loopcli_say(trouble, "a yes needs --reader NAME or --person NAME: 1 to 40 small letters, digits, points or lines");
    }
    return !loopcli_gave_the_other(cli, files, said) || loopcli_say(trouble, "the same reader has given the other answer");
}

static bool loopcli_read_note(const loopcli *cli, const loopcli_verdict_words *said, core_buf_t *note, const char **trouble) {
    size_t length;
    (void)core_buf_init(note, cli->work->runs_text, sizeof cli->work->runs_text);
    if (said->file != NULL && !cli->world->ops->read(cli->world->context, core_str_from_cstr(said->file), note)) {
        return loopcli_say(trouble, "the note cannot be read");
    }
    length = core_buf_len(note);
    if (looptext_is(said->word, "yes") || (length > 0 && length <= LOOPCLI_NOTE_MOST)) return true;
    return loopcli_say(trouble, "a no needs a note of 1 to 2,000 bytes");
}

bool loopcli_say_verdict(const loopcli *cli, const loopcli_words *more, const char **trouble) {
    loopcli_verdict_words said;
    ports_kfs_t files;
    core_buf_t note;
    if (!loopcli_read_words(more, &said)) return false;
    if (!loopwork_open(cli->work, cli->world) || !loopcli_open_reading(cli, said.run, &files)) return loopcli_say(trouble, "no such reading");
    if (!loopcli_is_asked(cli, &files, said.digest)) return loopcli_say(trouble, "not the digest that was asked for");
    if (!looptext_is(said.word, "yes") && !looptext_is(said.word, "no")) return loopcli_say(trouble, "say yes or no");
    if (!loopcli_check_reader(cli, &files, &said, trouble) || !loopcli_read_note(cli, &said, &note, trouble)) return false;
    return loopcli_write_verdict(cli, &files, &said, core_buf_str(&note)) || loopcli_say(trouble, "the verdict cannot be written");
}
