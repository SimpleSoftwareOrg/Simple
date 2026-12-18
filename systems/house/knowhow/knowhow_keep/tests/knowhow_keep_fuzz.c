#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/house/knowhow/knowhow_keep/tests/knowhow_keep_kit.h"
#include "systems/house/shared/house_articles/house_articles.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEPS_MAX = 40, ID_POOL = 6, BIG_PART = 20000 };

typedef struct fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} fuzz_reader;

static knowhow_keep_state state;
static house_articles_state shared;
static _Alignas(8) unsigned char payload[sizeof(knowhow_article_set) + 4u * 65536u];

static uint8_t next_byte(fuzz_reader *reader) {
    if (reader->place >= reader->size) return 0;
    return reader->data[reader->place++];
}

static uint32_t next_word(fuzz_reader *reader) {
    uint32_t word = 0;
    for (uint32_t index = 0; index < 4u; index++) word = (word << 8) | next_byte(reader);
    return word;
}

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t pick_id(fuzz_reader *reader) {
    uint8_t byte = next_byte(reader);
    if (byte == 0xFFu) return UINT32_MAX;
    if (byte == 0xFEu) return 0;
    return 1u + byte % ID_POOL;
}

static uint16_t pick_size(fuzz_reader *reader) {
    uint8_t byte = next_byte(reader);
    if (byte >= 0xF0u) return (uint16_t)(UINT16_MAX - (byte - 0xF0u));
    if (byte >= 0xE0u) return BIG_PART;
    return byte;
}

static void fold_shared(uint32_t bytes) {
    ev_head head = {.kind = KNOWHOW_ARTICLE_SET, .len = bytes};
    house_articles_module.selectors[0].folds[0].fold(&shared.book, &head, payload);
}

static void check_shared(void) {
    require(shared.book.count == state.book.count);
    for (uint32_t index = 0; index < state.book.count; index++) {
        const knowhow_keep_article *article = &state.book.articles[index];
        const house_articles_row *row = house_articles_find(&shared.book, article->article);
        require(row != NULL && row->version == article->latest && row->access == article->access);
    }
}

static void do_set(fuzz_reader *reader) {
    knowhow_article_set event = {.article = pick_id(reader), .version = next_byte(reader) % 40u, .editor = next_byte(reader),
                                 .category = (uint16_t)(next_byte(reader) * 2u), .access = next_byte(reader) % 4u,
                                 .flags = next_byte(reader) % 3u, .title_bytes = pick_size(reader), .body_bytes = pick_size(reader),
                                 .steps_bytes = pick_size(reader), .tags_bytes = pick_size(reader)};
    uint32_t tail = (uint32_t)event.title_bytes + event.body_bytes + event.steps_bytes + event.tags_bytes;
    uint8_t skew = next_byte(reader);
    if (skew < 8u && tail > skew) tail -= skew;
    if (skew == 9u) event.version = UINT32_MAX;
    memcpy(payload, &event, sizeof event);
    memset(payload + sizeof event, 'a' + (skew % 26u), tail);
    knowhow_kit_fold(&state, KNOWHOW_ARTICLE_SET, payload, (uint32_t)sizeof event + tail);
    fold_shared((uint32_t)sizeof event + tail);
}

static void do_stored(fuzz_reader *reader) {
    uint32_t article = pick_id(reader);
    uint32_t version = next_byte(reader) % 40u;
    uint32_t bytes = next_byte(reader) < 128u ? next_word(reader) : 0u;
    const knowhow_keep_version *known = knowhow_keep_version_of(knowhow_keep_find(&state.book, article), version);
    if (known != NULL && bytes == 0u) bytes = knowhow_keep_total(known->sizes);
    knowhow_kit_stored(&state, article, version, bytes);
}

static int32_t pick_day(fuzz_reader *reader) {
    static const int32_t days[] = {0, KNOWHOW_DAY_MIN - 1, KNOWHOW_DAY_MIN, 20800, KNOWHOW_DAY_MAX, KNOWHOW_DAY_MAX + 1, INT32_MIN};
    uint8_t byte = next_byte(reader);
    if (byte >= 7u) return (int32_t)next_word(reader);
    return days[byte];
}

static void do_readers(fuzz_reader *reader, uint32_t article) {
    knowhow_readers_set event = {.article = article, .editor = KIT_EDITOR};
    event.everyone = next_byte(reader) % 3u;
    event.count = next_byte(reader) % (KNOWHOW_READERS_PEOPLE + 2u);
    for (uint32_t place = 0; place < event.count && place < KNOWHOW_READERS_PEOPLE; place++) {
        event.people[place] = next_byte(reader) % 20u;
    }
    knowhow_kit_readers(&state, &event);
}

static void do_mark(fuzz_reader *reader, uint8_t choice) {
    uint32_t article = pick_id(reader);
    switch (choice) {
    case 0: knowhow_kit_link(&state, article, pick_id(reader), next_byte(reader) % 3u); break;
    case 1: knowhow_kit_checked(&state, article, next_byte(reader) % 40u, pick_day(reader)); break;
    case 2: knowhow_kit_archived(&state, article, next_byte(reader) % 3u); break;
    case 3: knowhow_kit_required(&state, article, next_word(reader), next_byte(reader) % 5u); break;
    case 4: do_readers(reader, article); break;
    default: knowhow_kit_read(&state, article, next_byte(reader) % 40u, next_byte(reader)); break;
    }
}

static void check_texts(void) {
    knowhow_keep_parts parts;
    for (uint32_t index = 0; index < state.book.count; index++) {
        const knowhow_keep_article *article = &state.book.articles[index];
        if (!knowhow_keep_text_of(&state.text, article->article, knowhow_keep_latest(article), &parts)) continue;
        for (uint32_t part = 0; part < KNOWHOW_KEEP_PARTS; part++) {
            require(parts.parts[part].ptr >= state.text.pool);
            require(parts.parts[part].ptr + parts.parts[part].len <= state.text.pool + state.text.used);
        }
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    fuzz_reader reader = {.data = data, .size = size};
    memset(&state, 0, sizeof state);
    memset(&shared, 0, sizeof shared);
    for (uint32_t step = 0; step < STEPS_MAX && reader.place < reader.size; step++) {
        uint8_t choice = next_byte(&reader) % 14u;
        if (choice < 5u) do_set(&reader);
        if (choice == 5u || choice == 6u) do_stored(&reader);
        if (choice == 7u) knowhow_kit_started(&state, next_word(&reader));
        if (choice >= 8u) do_mark(&reader, choice - 8u);
        require(knowhow_kit_sound(&state));
        check_shared();
    }
    check_texts();
    require(knowhow_keep_new_id(&state.book, size) != 0u || state.book.count > 0u);
    return 0;
}
