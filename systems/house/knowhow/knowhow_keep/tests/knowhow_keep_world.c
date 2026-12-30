#include "systems/house/knowhow/knowhow_keep/tests/knowhow_keep_world.h"

#include <string.h>

#include "lib/fmt/jw/jw.h"
#include "lib/sim/testfit/testfit.h"

const int64_t knowhow_world_time_us = 1797000000000000;

enum { KIT_ROW_BYTES = 16384, KIT_CELL_BYTES = 4096 };

static char kit_digits[ROWS_DIGITS_BYTES];
static char kit_row[KIT_ROW_BYTES];
static char kit_cells[KIT_CELL_BYTES];

static size_t knowhow_world_len(const char *text) {
    return text == NULL ? 0u : strlen(text);
}

void knowhow_world_add_person(knowhow_world *world, const knowhow_world_person *spec) {
    house_roles_person *slot = NULL;
    size_t name_len = knowhow_world_len(spec->name);
    size_t email_len = knowhow_world_len(spec->email);
    if (spec->number == 0u || spec->number > HOUSE_ROLES_PEOPLE) return;
    if (name_len > HOUSE_ROLES_TEXT || email_len > HOUSE_ROLES_TEXT) return;
    slot = &world->roles.people[spec->number - 1u];
    memset(slot, 0, sizeof *slot);
    slot->number = spec->number;
    slot->active = spec->active ? 1u : 0u;
    slot->name_bytes = testfit_u8(name_len);
    slot->email_bytes = testfit_u8(email_len);
    if (name_len > 0u) memcpy(slot->name, spec->name, name_len);
    if (email_len > 0u) memcpy(slot->email, spec->email, email_len);
}

void knowhow_world_reset(knowhow_world *world) {
    static const char owner_email[] = "owner@example.invalid";
    knowhow_world_person owner = {.name = "ZQ-WRITER-OLGA", .email = owner_email, .number = KNOWHOW_WORLD_OWNER,
                                     .active = true};
    knowhow_world_person staff = {.name = "ZQ-READER-SAM", .email = "staff@example.invalid",
                                     .number = KNOWHOW_WORLD_STAFF, .active = true};
    knowhow_world_person gone = {.name = "ZQ-INACTIVE-GIL", .email = "gone@example.invalid",
                                    .number = KNOWHOW_WORLD_INACTIVE, .active = false};
    memset(world, 0, sizeof *world);
    memcpy(world->roles.owners[0], owner_email, sizeof owner_email - 1u);
    world->roles.owner_bytes[0] = testfit_u8(sizeof owner_email - 1u);
    world->roles.owner_count = 1;
    knowhow_world_add_person(world, &owner);
    knowhow_world_add_person(world, &staff);
    knowhow_world_add_person(world, &gone);
}

knowhow_keep_article *knowhow_world_add_article(knowhow_world *world, uint32_t number, uint8_t access,
                                                   int64_t changed_us) {
    knowhow_keep_article *article = NULL;
    if (world->book.count >= KNOWHOW_KEEP_ARTICLES) return NULL;
    article = &world->book.articles[world->book.count];
    world->book.count++;
    memset(article, 0, sizeof *article);
    article->article = number;
    article->latest = 1;
    article->creator = KNOWHOW_WORLD_OWNER;
    article->access = access;
    article->kept = 1;
    article->created_us = changed_us;
    article->changed_us = changed_us;
    article->versions[0].number = 1;
    article->versions[0].editor = KNOWHOW_WORLD_OWNER;
    article->versions[0].time_us = changed_us;
    article->versions[0].stored = KNOWHOW_KEEP_STORED;
    return article;
}

static uint32_t knowhow_world_append_part(knowhow_text *pool, const char *part, uint16_t *size_out) {
    size_t length = knowhow_world_len(part);
    if (length > UINT16_MAX || pool->used > KNOWHOW_KEEP_POOL_BYTES) return 0;
    if (length + 1u > KNOWHOW_KEEP_POOL_BYTES - pool->used) return 0;
    if (length > 0u) memcpy(pool->pool + pool->used, part, length);
    pool->pool[pool->used + length] = 0;
    pool->used += testfit_u32(length + 1u);
    *size_out = testfit_u16(length);
    return testfit_u32(length + 1u);
}

static void knowhow_world_sync_version(knowhow_world *world, const knowhow_world_text_spec *spec,
                                          const uint16_t sizes[KNOWHOW_KEEP_PARTS]) {
    for (uint32_t index = 0; index < world->book.count; index++) {
        knowhow_keep_article *article = &world->book.articles[index];
        if (article->article != spec->article) continue;
        for (uint32_t ver = 0; ver < article->kept && ver < KNOWHOW_KEEP_VERSIONS; ver++) {
            if (article->versions[ver].number != spec->version) continue;
            memcpy(article->versions[ver].sizes, sizes, sizeof article->versions[ver].sizes);
        }
    }
}

static void knowhow_world_finish_text(knowhow_world *world, knowhow_text_entry *entry, uint32_t written) {
    if (written == 0u) return;
    world->text.used--;
    entry->bytes = written - 1u;
}

void knowhow_world_set_text(knowhow_world *world, const knowhow_world_text_spec *spec) {
    const char *raw[KNOWHOW_KEEP_PARTS] = {spec->title, spec->body, spec->steps, spec->tags};
    knowhow_text_entry *entry = NULL;
    uint32_t start = world->text.used;
    uint32_t written = 0;
    if (world->text.count >= KNOWHOW_KEEP_ARTICLES) return;
    entry = &world->text.entries[world->text.count];
    world->text.count++;
    memset(entry, 0, sizeof *entry);
    entry->article = spec->article;
    entry->version = spec->version;
    entry->start = start;
    for (uint32_t part = 0; part < KNOWHOW_KEEP_PARTS; part++) {
        written += knowhow_world_append_part(&world->text, raw[part], &entry->sizes[part]);
    }
    knowhow_world_finish_text(world, entry, written);
    knowhow_world_sync_version(world, spec, entry->sizes);
}

static uint32_t knowhow_world_reader_slot(knowhow_receipts *receipts, uint32_t person) {
    uint32_t found = knowhow_keep_reader(receipts, person);
    if (found < KNOWHOW_KEEP_READERS) return found;
    if (receipts->reader_count >= KNOWHOW_KEEP_READERS) return KNOWHOW_KEEP_READERS;
    found = receipts->reader_count;
    receipts->reader_count++;
    receipts->readers[found] = person;
    return found;
}

void knowhow_world_add_receipt(knowhow_world *world, uint32_t article, uint32_t version, uint32_t person) {
    knowhow_receipts *receipts = &world->receipts;
    uint32_t slot = knowhow_world_reader_slot(receipts, person);
    knowhow_receipt *target = NULL;
    if (slot >= KNOWHOW_KEEP_READERS) return;
    for (uint32_t index = 0; index < receipts->count && index < KNOWHOW_KEEP_ARTICLES; index++) {
        if (receipts->receipts[index].article == article) target = &receipts->receipts[index];
    }
    if (target == NULL && receipts->count < KNOWHOW_KEEP_ARTICLES) {
        target = &receipts->receipts[receipts->count];
        receipts->count++;
        memset(target, 0, sizeof *target);
        target->article = article;
    }
    if (target == NULL) return;
    target->version = version;
    target->readers |= (uint64_t)1u << slot;
}

knowhow_keep_read knowhow_world_read(knowhow_world *world, uint32_t person, uint32_t article, uint8_t rows) {
    knowhow_keep_read read = {
        .roles = &world->roles,
        .book = &world->book,
        .text = &world->text,
        .receipts = &world->receipts,
        .scratch = &world->scratch,
        .person = person,
        .article = article,
        .rows = rows,
    };
    return read;
}

bool knowhow_world_contains(const unsigned char *bytes, uint32_t length, const char *needle) {
    size_t needle_len = knowhow_world_len(needle);
    if (needle_len == 0u || needle_len > length) return false;
    for (uint32_t place = 0; place + needle_len <= length; place++) {
        if (memcmp(bytes + place, needle, needle_len) == 0) return true;
    }
    return false;
}

core_str_t knowhow_world_cell(const rows_data *data, rows_place place, const char *name, char *digits) {
    return rows_data_text(data, place, core_str_from_cstr(name), digits);
}

bool knowhow_world_cell_is(const rows_data *data, rows_place place, const char *name, const char *want) {
    core_str_t got = knowhow_world_cell(data, place, name, kit_digits);
    return got.ptr != NULL && core_str_eq(got, core_str_from_cstr(want));
}

bool knowhow_world_open_clean(const rows_table *table, const unsigned char *bytes, uint32_t length, rows_data *data) {
    rows_place found = {0};
    if (!rows_data_open(data, bytes, length, table)) return false;
    if (rows_data_unnamed(data, &found) || rows_data_idless(data, &found)) return false;
    return !rows_data_closed(data, 1u << ROWS_CLASS_STAFF);
}

static core_str_t knowhow_world_kept(void *context, uint8_t kind, core_str_t text) {
    (void)context;
    (void)kind;
    return text;
}

const char *knowhow_world_row(const rows_table *table, const unsigned char *bytes, uint32_t length) {
    rows_words words = {.place = kit_cells, .capacity = sizeof kit_cells, .shown = knowhow_world_kept, .broken = core_str_from_cstr("(broken)")};
    rows_data data;
    rows_place place = {0};
    core_buf_t out;
    json_writer_t writer;
    memset(kit_row, 0, sizeof kit_row);
    if (length == 0u) return "";
    if (!knowhow_world_open_clean(table, bytes, length, &data) || !rows_data_next(&data, &place)) return "no row";
    if (!core_buf_init(&out, kit_row, sizeof kit_row - 1u) || !json_w_init(&writer, &out)) return "no room";
    return rows_data_write(&data, place, &words, &writer) ? kit_row : "not written";
}

bool knowhow_world_same_bytes(const unsigned char *left, uint32_t left_len, const unsigned char *right,
                                 uint32_t right_len) {
    if (left_len != right_len) return false;
    return left_len == 0u || memcmp(left, right, left_len) == 0;
}
