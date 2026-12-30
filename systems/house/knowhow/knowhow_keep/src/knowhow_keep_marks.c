#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/house/knowhow/knowhow_keep/src/knowhow_keep_glue.h"

void knowhow_keep_book_unapplied(knowhow_book *state) {
    if (state->unapplied < UINT32_MAX) state->unapplied++;
}

static knowhow_keep_article *held(knowhow_book *state, uint32_t article) {
    uint32_t count = knowhow_keep_count(state);
    if (article == 0u) return NULL;
    for (uint32_t index = 0; index < count; index++) {
        if (state->articles[index].article == article) return &state->articles[index];
    }
    return NULL;
}

static bool reserved_clear(const uint8_t *reserved, size_t bytes) {
    uint32_t used = 0;
    for (size_t place = 0; place < bytes; place++) used |= reserved[place];
    return used == 0u;
}

static bool link_holds(const knowhow_book *state, const knowhow_linked *event) {
    if (event->editor == 0u || event->linked > 1u || event->target == event->article || !reserved_clear(event->reserved, sizeof event->reserved)) return false;
    return knowhow_keep_find(state, event->target) != NULL;
}

static bool add_link(knowhow_keep_article *article, uint32_t target) {
    uint32_t count = knowhow_keep_links(article);
    if (count >= KNOWHOW_KEEP_LINKS || knowhow_keep_linked(article, target)) return false;
    article->marks.links[count] = target;
    article->marks.link_count = core_at_most_u8(count + 1u, KNOWHOW_KEEP_LINKS);
    return true;
}

static bool drop_link(knowhow_keep_article *article, uint32_t target) {
    uint32_t count = knowhow_keep_links(article);
    uint32_t place = 0;
    while (place < count && article->marks.links[place] != target) place++;
    if (place >= count) return false;
    memmove(&article->marks.links[place], &article->marks.links[place + 1u], (count - place - 1u) * sizeof article->marks.links[0]);
    article->marks.links[count - 1u] = 0;
    article->marks.link_count = core_at_most_u8(count - 1u, KNOWHOW_KEEP_LINKS - 1u);
    return true;
}

void knowhow_keep_book_on_linked(knowhow_book *state, const ev_head *head, const knowhow_linked *event) {
    knowhow_keep_article *article = held(state, event->article);
    bool changed = false;
    (void)head;
    if (article != NULL && link_holds(state, event)) {
        changed = event->linked == 1u ? add_link(article, event->target) : drop_link(article, event->target);
    }
    if (!changed) knowhow_keep_book_unapplied(state);
}

void knowhow_keep_book_on_checked(knowhow_book *state, const ev_head *head, const knowhow_checked *event) {
    knowhow_keep_article *article = held(state, event->article);
    (void)head;
    if (article == NULL || event->version == 0u || event->version > article->latest || event->checker == 0u ||
        event->day < KNOWHOW_DAY_MIN || event->day > KNOWHOW_DAY_MAX) {
        knowhow_keep_book_unapplied(state);
        return;
    }
    article->marks.checked_version = event->version;
    article->marks.checker = event->checker;
    article->marks.checked_day = event->day;
}

void knowhow_keep_book_on_archived(knowhow_book *state, const ev_head *head, const knowhow_archived *event) {
    knowhow_keep_article *article = held(state, event->article);
    (void)head;
    if (article == NULL || event->editor == 0u || event->archived > 1u || !reserved_clear(event->reserved, sizeof event->reserved) ||
        article->marks.archived == event->archived) {
        knowhow_keep_book_unapplied(state);
        return;
    }
    article->marks.archived = event->archived;
}

void knowhow_keep_book_on_required_set(knowhow_book *state, const ev_head *head, const knowhow_required_set *event) {
    knowhow_keep_article *article = held(state, event->article);
    (void)head;
    if (article == NULL || event->editor == 0u || event->roles > KNOWHOW_ROLES_ALL || !reserved_clear(event->reserved, sizeof event->reserved) ||
        (article->marks.roles == event->roles && article->marks.positions == event->positions)) {
        knowhow_keep_book_unapplied(state);
        return;
    }
    article->marks.roles = event->roles;
    article->marks.positions = event->positions;
}

static bool listed_before(const knowhow_readers_set *event, uint32_t place) {
    for (uint32_t index = 0; index < place; index++) {
        if (event->people[index] == event->people[place]) return true;
    }
    return false;
}

static bool people_hold(const knowhow_readers_set *event) {
    for (uint32_t place = 0; place < KNOWHOW_READERS_PEOPLE; place++) {
        bool listed = place < event->count;
        if (listed != (event->people[place] != 0u)) return false;
        if (listed && listed_before(event, place)) return false;
    }
    return true;
}

static bool readers_hold(const knowhow_readers_set *event) {
    if (event->editor == 0u || event->everyone > 1u || event->count > KNOWHOW_READERS_PEOPLE) return false;
    return (event->reserved[0] | event->reserved[1]) == 0u && people_hold(event);
}

static bool readers_same(const knowhow_keep_marks *marks, const knowhow_readers_set *event) {
    if (marks->everyone != event->everyone || marks->reader_count != event->count) return false;
    return memcmp(marks->readers, event->people, sizeof marks->readers) == 0;
}

void knowhow_keep_book_on_readers_set(knowhow_book *state, const ev_head *head, const knowhow_readers_set *event) {
    knowhow_keep_article *article = held(state, event->article);
    (void)head;
    if (article == NULL || !readers_hold(event) || readers_same(&article->marks, event)) {
        knowhow_keep_book_unapplied(state);
        return;
    }
    article->marks.everyone = event->everyone;
    article->marks.reader_count = event->count;
    memcpy(article->marks.readers, event->people, sizeof article->marks.readers);
}
