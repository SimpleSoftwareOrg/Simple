#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/buildask/buildask.h"
#include "lib/fmt/nameno/nameno.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/mod/buildwork/catalog/buildwork_read.h"
#include "lib/mod/buildwork/catalog/src/buildwork_rules.h"

static bool is_of_work(core_str_t line) {
    static const char *const words[] = {"project ", "kind ", "modes ", "targets ", "part "};
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) {
        if (core_str_starts_with(line, core_str_from_cstr(words[index]))) return true;
    }
    return false;
}

static bool number_of_lines(core_str_t question, core_buf_t *scratch, uint64_t *work) {
    core_str_t line;
    core_str_t rest = question;
    core_buf_truncate(scratch, 0);
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        if (!is_of_work(line)) continue;
        core_buf_put_str(scratch, line);
        core_buf_put_char(scratch, '\n');
    }
    return !core_buf_overflow(scratch) && nameno_of(core_buf_str(scratch), work);
}

bool buildwork_work_number(core_str_t question, core_buf_t *scratch, uint64_t *work) {
    buildask_question read;
    *work = 0;
    return buildask_question_read(question, &read) && number_of_lines(question, scratch, work);
}

bool buildwork_check_number(core_str_t project, core_str_t name, uint64_t *check) {
    char room[BUILDWORK_NAME_MOST + 1];
    core_buf_t whole;
    *check = 0;
    if (project.len == 0 || name.len == 0 || !core_buf_init(&whole, room, sizeof room)) return false;
    core_buf_put_str(&whole, project);
    core_buf_put_char(&whole, ':');
    core_buf_put_str(&whole, name);
    return !core_buf_overflow(&whole) && nameno_check(core_buf_str(&whole), check);
}

static bool same_digest(const uint8_t digest[BUILDWORK_DIGEST_BYTES], const buildask_digest *other) {
    return memcmp(digest, other->bytes, BUILDWORK_DIGEST_BYTES) == 0;
}

static bool digests_fit(const buildwork_asked *asked, const buildask_question *question) {
    if (!same_digest(asked->key, &question->key) || !same_digest(asked->tree, &question->tree)) return false;
    if (!same_digest(asked->required, &question->required) || !same_digest(asked->asker, &question->asker)) return false;
    return (asked->against != 0) == buildwork_digest_set(question->against.bytes);
}

static uint64_t targets_of(const buildask_question *question) {
    uint64_t names = question->targets.len == 0 ? 0 : 1;
    for (size_t index = 0; index < question->targets.len; index++) {
        if (question->targets.ptr[index] == ' ') names++;
    }
    return names * buildwork_mode_count(question->modes);
}

static bool numbers_fit(const buildwork_asked *asked, const buildask_question *question) {
    if (asked->kind != question->kind || asked->use != question->use || asked->modes != question->modes) return false;
    if (asked->part != question->part || asked->parts != question->parts) return false;
    return (asked->fresh != 0) == (question->store == BUILDASK_STORE_NONE) && asked->targets == targets_of(question);
}

static bool length_fits(const buildwork_asked *asked, size_t length) {
    bool behind_it = asked->first_try == 0 && length <= BUILDWORK_QUESTION_MOST;
    return asked->question_bytes == (behind_it ? length : 0);
}

static bool is_the_text(const buildwork_asked *asked, core_str_t question) {
    uint8_t digest[SHA256_BYTES];
    return sha256_of(question.ptr, question.len, digest) && memcmp(asked->question, digest, sizeof digest) == 0;
}

bool buildwork_text_fits(const buildwork_asked *asked, core_str_t question, core_buf_t *scratch) {
    buildask_question read;
    uint64_t work = 0;
    if (!length_fits(asked, question.len) || !is_the_text(asked, question)) return false;
    if (!buildask_question_read(question, &read) || !digests_fit(asked, &read) || !numbers_fit(asked, &read)) return false;
    return number_of_lines(question, scratch, &work) && asked->work == work;
}
