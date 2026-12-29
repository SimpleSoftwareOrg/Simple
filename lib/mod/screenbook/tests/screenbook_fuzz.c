#include <stdlib.h>
#include <string.h>

#include "lib/mod/screenbook/catalog/screenbook_book.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { OP_BYTES = 8, OPS_MOST = 600, NAMES = 5, TAIL_BYTES = 64, RAW_LEAST = 45, CROWD = 150 };

static const char *const names[NAMES] = {"a", "b", "ab", "nights", "month"};
static screenbook_book book;
static unsigned char tail_bytes[TAIL_BYTES];

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t name_code(uint8_t code) {
    return code % (NAMES + CROWD);
}

static uint16_t put_name(uint8_t code) {
    uint32_t number = name_code(code);
    if (number < NAMES) {
        size_t bytes = strlen(names[number]);
        memcpy(tail_bytes, names[number], bytes);
        return (uint16_t)bytes;
    }
    tail_bytes[0] = 'p';
    tail_bytes[1] = (unsigned char)('0' + number / 10u);
    tail_bytes[2] = (unsigned char)('0' + number % 10u);
    return 3;
}

static uint32_t pick_number(uint8_t code) {
    if (code < 100) return book.last_number + 1u;
    if (code < 110) return code - 100u;
    uint32_t back = code - 110u;
    return back < book.last_number ? book.last_number - back : 0;
}

static uint32_t standing(uint16_t name_bytes, uint8_t kind) {
    screenbook_name name = {.name = {.ptr = (const char *)tail_bytes, .len = name_bytes}, .kind = kind};
    const screenbook_document *document = screenbook_document_of(&book, &name);
    return document == NULL ? 0 : document->current;
}

static void fold_one(const uint8_t *code, const ev_head *head) {
    uint16_t name_bytes = put_name(code[1]);
    uint8_t kind = (uint8_t)(1 + (code[2] & 1));
    uint16_t reason_bytes = code[3] % 5u;
    uint16_t text_bytes = code[4] % 9u;
    uint32_t seen = code[5] < 220 ? standing(name_bytes, kind) : code[5];
    uint32_t number = pick_number(code[6]);
    ev_bytes tail = {.bytes = tail_bytes, .len = (uint32_t)name_bytes + reason_bytes + text_bytes};
    memset(tail_bytes + name_bytes, code[7], TAIL_BYTES - name_bytes);
    if (code[7] == UINT8_MAX) tail.len--;
    if (code[0] % 3u == 0) {
        screenbook_tried event = {.number = number, .kind = kind, .doer = 1, .name_bytes = name_bytes, .reason_bytes = reason_bytes,
                                  .text_bytes = text_bytes};
        screenbook_book_on_tried(&book, head, &event, tail);
    } else if (code[0] % 3u == 1) {
        screenbook_kept event = {.number = number, .seen = seen, .kind = kind, .doer = 2, .how = 1, .name_bytes = name_bytes,
                                 .reason_bytes = reason_bytes, .text_bytes = text_bytes};
        screenbook_answer answer = screenbook_may_keep(&book, &event, tail);
        uint64_t changes = book.changes;
        screenbook_book_on_kept(&book, head, &event, tail);
        require(book.changes == changes + (answer == SCREENBOOK_TAKEN ? 1u : 0u));
        require(answer != SCREENBOOK_TAKEN || standing(name_bytes, kind) == number);
    } else {
        screenbook_dropped event = {.number = code[5] < 220 && seen != 0 ? seen : number, .kind = kind, .doer = 1,
                                    .what = (uint8_t)(1 + (code[2] >> 1) % 3u), .name_bytes = name_bytes, .reason_bytes = reason_bytes};
        tail.len = (uint32_t)name_bytes + reason_bytes;
        screenbook_book_on_dropped(&book, head, &event, tail);
    }
}

static void check_documents(void) {
    require(book.document_count <= SCREENBOOK_DOCUMENTS);
    for (uint32_t place = 0; place < book.document_count; place++) {
        const screenbook_document *document = &book.documents[place];
        screenbook_name name = {.name = {.ptr = document->name, .len = document->name_bytes}, .whose = document->whose, .kind = document->kind};
        screenbook_found found;
        bool stands = screenbook_now(&book, &name, &found);
        require(stands == (document->current != 0));
        require(!stands || (found.version->kept && found.text.len != 0 && core_str_eq(found.name, name.name)));
        require(screenbook_document_of(&book, &name) == document);
        uint32_t before = screenbook_before(&book, &name);
        require(before == 0 || screenbook_a_version(&book, before, &found));
    }
}

static void check_store(void) {
    uint32_t sum = 0;
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) {
        const screenbook_version *version = &book.versions[place];
        uint32_t starts = 0;
        sum += version->text_bytes;
        for (uint32_t other = 0; other < SCREENBOOK_VERSIONS; other++) {
            starts += book.versions[other].number != 0 && book.versions[other].text_at < version->text_at ? book.versions[other].text_bytes : 0;
        }
        require(version->number == 0 ? version->text_at == 0 : version->text_at == starts);
    }
    require(sum == book.store_used);
}

static void check_versions(void) {
    uint32_t tries = 0;
    for (uint32_t place = 0; place < SCREENBOOK_VERSIONS; place++) {
        const screenbook_version *version = &book.versions[place];
        screenbook_found found;
        require(version->number <= book.last_number);
        if (version->number == 0) continue;
        require(screenbook_a_version(&book, version->number, &found) && found.version == version);
        if (!version->kept) tries++;
    }
    require(tries <= SCREENBOOK_TRIES);
}

static void fuzz_raw(const uint8_t *data, size_t size) {
    screenbook_kept event;
    ev_head head = {.seq = 1, .time_us = 1};
    memcpy(&event, data, sizeof event);
    screenbook_book_on_kept(&book, &head, &event, (ev_bytes){.bytes = data + sizeof event, .len = (uint32_t)(size - sizeof event)});
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0 || size > UINT32_MAX) return 0;
    memset(&book, 0, sizeof book);
    if (data[0] == UINT8_MAX && size >= RAW_LEAST) {
        fuzz_raw(data + 1, size - 1);
    } else {
        size_t count = (size - 1) / OP_BYTES;
        if (count > OPS_MOST) count = OPS_MOST;
        for (size_t index = 0; index < count; index++) {
            ev_head head = {.seq = index + 1, .time_us = (int64_t)index};
            fold_one(data + 1 + index * OP_BYTES, &head);
        }
    }
    check_documents();
    check_versions();
    check_store();
    return 0;
}
