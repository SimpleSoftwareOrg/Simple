#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/personkeys/src/personkeys_parts.h"
#include "lib/fmt/sha256/sha256.h"

enum { FILE_MODE = 0600 };

static const char book_words[] = "peoplek2";
static const char list_words[] = "peopleg2";
static const char old_book_words[] = "peoplek1";
static const char old_list_words[] = "peopleg1";

typedef struct file_plan {
    ports_kfs_t dir;
    core_str_t name;
    const char *words;
    const char *old_words;
    void *file;
    size_t fixed_bytes;
    size_t row_bytes;
    size_t most;
} file_plan;

static file_plan book_plan(personkeys *store) {
    return (file_plan){.dir = store->config.dir,
                       .name = store->config.file,
                       .words = book_words,
                       .old_words = old_book_words,
                       .file = &store->book,
                       .fixed_bytes = offsetof(personkeys_book, rows),
                       .row_bytes = sizeof(personkeys_row),
                       .most = PERSONKEYS_ROWS};
}

static file_plan list_plan(personkeys *store) {
    return (file_plan){.dir = store->config.list_dir,
                       .name = store->config.list_file,
                       .words = list_words,
                       .old_words = old_list_words,
                       .file = &store->list,
                       .fixed_bytes = offsetof(personkeys_list, rows),
                       .row_bytes = sizeof(personkeys_gone),
                       .most = PERSONKEYS_GONE_MOST};
}

static bool sum_of(const void *file, size_t bytes, uint8_t sum[SHA256_BYTES]) {
    const uint8_t *whole = file;
    return sha256_of(whole + SHA256_BYTES, bytes - SHA256_BYTES, sum);
}

static bool old_form(const file_plan *plan) {
    const personkeys_head *head = plan->file;
    return memcmp(head->words, plan->old_words, sizeof head->words) == 0;
}

static bool words_sound(const file_plan *plan) {
    const personkeys_head *head = plan->file;
    if (old_form(plan)) return personkeys_number(head->last_waiting, sizeof head->last_waiting) == 0u;
    return memcmp(head->words, plan->words, sizeof head->words) == 0;
}

static bool head_sound(const file_plan *plan, size_t bytes) {
    const personkeys_head *head = plan->file;
    uint8_t sum[SHA256_BYTES];
    size_t count = personkeys_number(head->count, sizeof head->count);
    if (bytes < plan->fixed_bytes || count > plan->most) return false;
    if (!words_sound(plan) || bytes != plan->fixed_bytes + count * plan->row_bytes) return false;
    return sum_of(plan->file, bytes, sum) && memcmp(sum, head->sum, sizeof sum) == 0;
}

static personkeys_rc plan_load(const file_plan *plan, size_t *count) {
    size_t bytes = 0;
    size_t most = plan->fixed_bytes + plan->most * plan->row_bytes;
    ports_kfs_err_t result = plan->dir.ops->read_all(plan->dir.ctx, plan->name, (ports_room_t){plan->file, most}, &bytes);
    if (result == PORTS_KFS_E_NOT_FOUND) return PERSONKEYS_E_ABSENT;
    if (result == PORTS_KFS_E_TOO_BIG) return PERSONKEYS_E_STORE;
    if (result != PORTS_KFS_OK) return PERSONKEYS_E_FILE;
    if (bytes > most || !head_sound(plan, bytes)) return PERSONKEYS_E_STORE;
    const personkeys_head *head = plan->file;
    *count = personkeys_number(head->count, sizeof head->count);
    return PERSONKEYS_OK;
}

static bool plan_save(const personkeys *store, const file_plan *plan, size_t count) {
    personkeys_head *head = plan->file;
    size_t bytes = plan->fixed_bytes + count * plan->row_bytes;
    memset(head, 0, sizeof *head);
    memcpy(head->words, plan->words, sizeof head->words);
    uint32_t count_u32 = 0;
    if (!core_narrow_u32(count, &count_u32)) return false;
    personkeys_number_put(head->count, sizeof head->count, count_u32);
    personkeys_number_put(head->last_waiting, sizeof head->last_waiting, store->last_waiting);
    return sum_of(plan->file, bytes, head->sum) &&
           plan->dir.ops->replace(plan->dir.ctx, plan->name, (ports_bytes_t){plan->file, bytes}, FILE_MODE) == PORTS_KFS_OK;
}

static uint32_t last_in(const personkeys *store, bool old) {
    const personkeys_head *head = &store->book.head;
    const personkeys_row *row = &store->book.rows[store->count - 1u];
    if (!old) return personkeys_number(head->last_waiting, sizeof head->last_waiting);
    return personkeys_waits(row) ? personkeys_owner_of(row->owner).number : 0u;
}

personkeys_rc personkeys_book_load(personkeys *store) {
    file_plan plan = book_plan(store);
    personkeys_rc result = plan_load(&plan, &store->count);
    if (result != PERSONKEYS_OK) return result;
    if (!personkeys_book_sound(store, old_form(&plan))) return PERSONKEYS_E_STORE;
    store->last_waiting = last_in(store, old_form(&plan));
    return PERSONKEYS_OK;
}

personkeys_rc personkeys_list_load(personkeys *store, size_t *count) {
    file_plan plan = list_plan(store);
    personkeys_rc result = plan_load(&plan, count);
    if (result == PERSONKEYS_E_STORE) return PERSONKEYS_E_LIST;
    if (result != PERSONKEYS_OK) return result;
    return personkeys_list_sound(store, *count, old_form(&plan)) ? PERSONKEYS_OK : PERSONKEYS_E_LIST;
}

bool personkeys_book_save(personkeys *store) {
    file_plan plan = book_plan(store);
    store->settled = plan_save(store, &plan, store->count);
    return store->settled;
}

size_t personkeys_list_fill(personkeys *store) {
    size_t count = 0;
    for (size_t place = 0; place < store->count; place++) {
        const personkeys_row *row = &store->book.rows[place];
        if (row->versions > 0u && !personkeys_waits(row)) continue;
        personkeys_gone gone = {.lives = row->versions > 0u ? 1u : 0u};
        memcpy(gone.owner, row->owner, sizeof gone.owner);
        memcpy(gone.day, row->day, sizeof gone.day);
        if (memcmp(&store->list.rows[count], &gone, sizeof gone) != 0) store->settled = false;
        store->list.rows[count] = gone;
        count++;
    }
    return count;
}

personkeys_rc personkeys_settle(personkeys *store) {
    if (store->settled) return PERSONKEYS_OK;
    file_plan plan = list_plan(store);
    size_t listed = personkeys_list_fill(store);
    if (!plan_save(store, &plan, listed) || !personkeys_book_save(store)) return PERSONKEYS_E_FILE;
    store->erasures = personkeys_erased(store);
    return PERSONKEYS_OK;
}
