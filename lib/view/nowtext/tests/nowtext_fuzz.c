#include <stdlib.h>

#include "lib/view/nowtext/tests/nowtext_kit.h"

enum { FUZZ_ROWS = 40, FUZZ_LISTS = 4, FUZZ_FOLDERS = 3 };

typedef struct fuzz_bytes {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_bytes;

static nowtext_row fuzz_rows[FUZZ_LISTS][FUZZ_ROWS];
static core_str_t fuzz_folders[FUZZ_LISTS][FUZZ_ROWS][FUZZ_FOLDERS];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t take(fuzz_bytes *bytes) {
    if (bytes->place >= bytes->size) return 0;
    return bytes->data[bytes->place++];
}

static core_str_t take_text(fuzz_bytes *bytes) {
    size_t begin = take(bytes);
    size_t length = take(bytes) * 2u;
    if (begin > bytes->size) begin = bytes->size;
    if (length > bytes->size - begin) length = bytes->size - begin;
    return (core_str_t){(const char *)bytes->data + begin, length};
}

static nowtext_row take_row(fuzz_bytes *bytes, core_str_t *folders) {
    uint32_t number = take(bytes);
    uint32_t minutes = take(bytes);
    nowtext_row row = nowtext_kit_row(number, "", "", minutes);
    uint32_t marks = take(bytes);
    row.title = take_text(bytes);
    row.project = take_text(bytes);
    row.kind = row.project;
    row.folders = folders;
    row.folder_count = marks % 4u;
    row.waits_for = (nowtext_wait)(marks / 4u % 6u);
    row.for_asker = marks >= 128u;
    row.sign_ms = row.since_ms + take(bytes) * 60000u;
    for (uint32_t index = 0; index < FUZZ_FOLDERS; index++) folders[index] = take_text(bytes);
    return row;
}

static nowtext_list take_list(fuzz_bytes *bytes, uint32_t number) {
    uint32_t kinds = take(bytes) % 4u + 1u;
    uint32_t count = take(bytes) % (FUZZ_ROWS + 1u);
    for (uint32_t index = 0; index < count; index++) {
        fuzz_rows[number][index] = index < kinds ? take_row(bytes, fuzz_folders[number][index]) : fuzz_rows[number][index - kinds];
    }
    return (nowtext_list){.rows = fuzz_rows[number], .count = count, .unknown = false};
}

static void check(const nowtext_question *question, const nowtext_answer *answer) {
    uint32_t sums[NOWTEXT_SECTIONS];
    for (uint32_t section = 0; section < NOWTEXT_SECTIONS; section++) {
        sums[section] = answer->shown[section] + answer->left_out[section];
        require(sums[section] == 0 || answer->shown[section] != 0);
    }
    if (question->project.len != 0 || question->folder.len != 0) return;
    require(sums[NOWTEXT_TROUBLE] == question->trouble.count && sums[NOWTEXT_LANDED] == question->landed.count);
    require(sums[NOWTEXT_AT_WORK] == question->work.count);
    require(sums[NOWTEXT_FOR_PERSON] + sums[NOWTEXT_OTHER] == question->waiting.count);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_bytes bytes = {data, size, 0};
    nowtext_question question = nowtext_kit_question();
    nowtext_answer answer;
    uint32_t marks = take(&bytes);
    core_str_t text;
    if (size == 0) return 0;
    if ((marks & 1u) != 0) question.project = take_text(&bytes);
    if ((marks & 2u) != 0) question.folder = take_text(&bytes);
    question.trouble = take_list(&bytes, 0);
    question.work = take_list(&bytes, 1);
    question.landed = take_list(&bytes, 2);
    question.waiting = take_list(&bytes, 3);
    text = nowtext_kit_text(&question, &answer);
    require(text.len > 0 && text.len <= 4000u && nowtext_kit_is_clean(text));
    check(&question, &answer);
    return 0;
}
