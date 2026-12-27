#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/fmt/jdom/jdom.h"
#include "systems/house/knowhow/knowhow_keep/tests/knowhow_keep_world.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { FUZZ_ARTICLES_MAX = 24, FUZZ_CAPACITY = 8192, FUZZ_JSON_ROOM = 32768, FUZZ_ARENA_ROOM = 65536 };

typedef struct knowhow_read_fuzz_reader {
    const uint8_t *data;
    size_t size;
    size_t place;
} knowhow_read_fuzz_reader;

static knowhow_world fuzz_world;
static unsigned char fuzz_buf[FUZZ_CAPACITY];
static char fuzz_json[FUZZ_JSON_ROOM];
static char fuzz_words[2048];
static unsigned char fuzz_arena[FUZZ_ARENA_ROOM];
static uint32_t fuzz_secret_ids[FUZZ_ARTICLES_MAX];
static uint32_t fuzz_secret_count;

static uint8_t knowhow_read_fuzz_byte(knowhow_read_fuzz_reader *reader) {
    if (reader->place >= reader->size) return 0;
    return reader->data[reader->place++];
}

static void knowhow_read_fuzz_require(bool holds) {
    if (!holds) abort();
}

static bool knowhow_read_fuzz_is_secret(uint32_t article) {
    for (uint32_t index = 0; index < fuzz_secret_count; index++) {
        if (fuzz_secret_ids[index] == article) return true;
    }
    return false;
}

static bool knowhow_read_fuzz_has_link(const knowhow_keep_article *article, uint32_t target) {
    for (uint32_t index = 0; index < article->marks.link_count; index++) {
        if (article->marks.links[index] == target) return true;
    }
    return false;
}

static void knowhow_read_fuzz_add_links(knowhow_keep_article *article, knowhow_read_fuzz_reader *reader, uint32_t count) {
    uint8_t wanted = knowhow_read_fuzz_byte(reader) % 4u;
    article->marks.link_count = 0;
    for (uint8_t index = 0; index < wanted && count > 0u; index++) {
        uint32_t target = 1u + (knowhow_read_fuzz_byte(reader) % count);
        if (knowhow_read_fuzz_has_link(article, target)) continue;
        article->marks.links[article->marks.link_count++] = target;
    }
}

static void knowhow_read_fuzz_build(knowhow_read_fuzz_reader *reader) {
    uint32_t count = knowhow_read_fuzz_byte(reader) % FUZZ_ARTICLES_MAX;
    fuzz_secret_count = 0;
    knowhow_world_reset(&fuzz_world);
    for (uint32_t index = 1; index <= count; index++) {
        uint8_t flags = knowhow_read_fuzz_byte(reader);
        uint8_t access = (flags & 1u) != 0u ? KNOWHOW_ACCESS_OWNERS : KNOWHOW_ACCESS_STAFF;
        knowhow_keep_article *article = knowhow_world_add_article(
            &fuzz_world, index, access, knowhow_world_time_us + (int64_t)(flags & 0x7Fu) * 1000);
        knowhow_world_text_spec spec = {"Title", "Some body.", "One step", "ops", index, 1};
        article->marks.archived = (flags & 2u) != 0u ? 1u : 0u;
        article->marks.everyone = (flags & 4u) != 0u ? 1u : 0u;
        knowhow_read_fuzz_add_links(article, reader, count);
        if ((flags & 8u) == 0u) knowhow_world_set_text(&fuzz_world, &spec);
        if ((flags & 16u) != 0u) knowhow_world_add_receipt(&fuzz_world, index, 1, KNOWHOW_WORLD_STAFF);
        if (access == KNOWHOW_ACCESS_OWNERS) fuzz_secret_ids[fuzz_secret_count++] = index;
    }
}

static void knowhow_read_fuzz_check_id(core_str_t text, bool is_staff) {
    uint32_t number = 0;
    uint32_t piece = 0;
    knowhow_read_fuzz_require(knowhow_keep_from_text(text, &number, &piece));
    if (is_staff) knowhow_read_fuzz_require(!knowhow_read_fuzz_is_secret(number));
}

static core_str_t knowhow_read_fuzz_keep(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

static void knowhow_read_fuzz_check_links(const rows_data *data, rows_place place, bool is_staff) {
    rows_words words = {.place = fuzz_words, .capacity = sizeof fuzz_words,
                        .shown = knowhow_read_fuzz_keep, .broken = core_str_from_cstr("(broken)")};
    core_buf_t buffer;
    json_writer_t writer;
    core_arena_t arena;
    const json_value_t *root = NULL;
    const json_value_t *links = NULL;
    knowhow_read_fuzz_require(core_buf_init(&buffer, fuzz_json, sizeof fuzz_json));
    knowhow_read_fuzz_require(json_w_init(&writer, &buffer));
    knowhow_read_fuzz_require(rows_data_write(data, place, &words, &writer) && json_w_done(&writer));
    knowhow_read_fuzz_require(core_arena_init(&arena, fuzz_arena, sizeof fuzz_arena));
    knowhow_read_fuzz_require(json_parse(&arena, core_buf_str(&buffer), NULL, &root, NULL) == JSON_OK);
    links = json_obj_get(root, core_str_from_cstr("links"));
    for (size_t index = 0; index < json_len(links); index++) {
        core_str_t link_id = {0};
        knowhow_read_fuzz_require(json_get_str(json_obj_get(json_at(links, index), core_str_from_cstr("id")), &link_id));
        knowhow_read_fuzz_check_id(link_id, is_staff);
    }
}

static void knowhow_read_fuzz_check_data(const rows_table *table, uint32_t bytes, bool is_staff) {
    rows_data data;
    rows_place place = {0};
    char digits[ROWS_DIGITS_BYTES];
    knowhow_read_fuzz_require(knowhow_world_open_clean(table, fuzz_buf, bytes, &data));
    while (rows_data_next(&data, &place)) {
        knowhow_read_fuzz_check_id(knowhow_world_cell(&data, place, "id", digits), is_staff);
        if (table == &knowhow_keep_page_table) knowhow_read_fuzz_check_links(&data, place, is_staff);
    }
}

static uint32_t knowhow_read_fuzz_person(knowhow_read_fuzz_reader *reader) {
    static const uint32_t choices[6] = {
        KNOWHOW_WORLD_OWNER, KNOWHOW_WORLD_STAFF, KNOWHOW_WORLD_INACTIVE,
        KNOWHOW_WORLD_UNKNOWN, 0, 129,
    };
    return choices[knowhow_read_fuzz_byte(reader) % 6u];
}

static void knowhow_read_fuzz_run_list(const knowhow_keep_read *read, uint32_t capacity, bool opens, bool is_staff) {
    uint32_t bytes = 0;
    bool list_ok = knowhow_keep_list_collect(read, fuzz_buf, capacity, &bytes);
    knowhow_read_fuzz_require(bytes <= capacity && bytes <= ROWS_TAIL_MAX);
    if (!opens || read->rows < 1u || read->rows > 40u) knowhow_read_fuzz_require(!list_ok && bytes == 0u);
    if (list_ok) knowhow_read_fuzz_check_data(&knowhow_keep_page_table, bytes, is_staff);
}

static void knowhow_read_fuzz_run_article(const knowhow_keep_read *read, uint32_t capacity, bool opens, bool is_staff) {
    uint32_t bytes = 0;
    bool art_ok = knowhow_keep_article_collect(read, fuzz_buf, capacity, &bytes);
    knowhow_read_fuzz_require(bytes <= capacity && bytes <= ROWS_TAIL_MAX);
    if (!opens) knowhow_read_fuzz_require(!art_ok && bytes == 0u);
    if (art_ok && bytes > 0u) knowhow_read_fuzz_check_data(&knowhow_keep_page_table, bytes, is_staff);
    if (is_staff && knowhow_read_fuzz_is_secret(read->article)) {
        knowhow_read_fuzz_require(!knowhow_keep_sees(read));
        knowhow_read_fuzz_require(art_ok && bytes == 0u);
    }
}

static void knowhow_read_fuzz_run_reads(const knowhow_keep_read *read, uint32_t capacity, bool opens, bool is_staff) {
    knowhow_read_fuzz_run_list(read, capacity, opens, is_staff);
    knowhow_read_fuzz_run_article(read, capacity, opens, is_staff);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    knowhow_read_fuzz_reader reader = {.data = data, .size = size};
    uint32_t person = knowhow_read_fuzz_person(&reader);
    bool opens = person == KNOWHOW_WORLD_OWNER || person == KNOWHOW_WORLD_STAFF;
    bool is_staff = person == KNOWHOW_WORLD_STAFF;
    knowhow_keep_read read;
    uint32_t capacity = 0;
    knowhow_read_fuzz_build(&reader);
    read = knowhow_world_read(&fuzz_world, person, knowhow_read_fuzz_byte(&reader) % 28u,
                                 knowhow_read_fuzz_byte(&reader) % 45u);
    read.line = knowhow_read_fuzz_byte(&reader) % 10u;
    read.before = knowhow_read_fuzz_byte(&reader) % 30u;
    read.to_read = (knowhow_read_fuzz_byte(&reader) & 1u) != 0u;
    read.may_press = (knowhow_read_fuzz_byte(&reader) & 1u) != 0u;
    capacity = ((uint32_t)knowhow_read_fuzz_byte(&reader) * 32u) % (FUZZ_CAPACITY + 1u);
    knowhow_read_fuzz_run_reads(&read, capacity, opens, is_staff);
    return 0;
}
