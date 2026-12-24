#include "tools/hwmeter/hwnet.h"

#include <string.h>

#include "lib/base/core/parse.h"
#include "tools/hwmeter/hwparts.h"

enum { HWNET_TEXT_BYTES = 32, HWNET_KIB = 1024, HWNET_MILLE = 1000, HWNET_MEGABIT_BYTES = 125000, HWNET_MOST_MEGABITS = 1000000000 };

static core_str_t hwnet_peek(hwread *reader, const hwnet_card *card, const char *file, char *into) {
    core_buf_t path;
    int64_t length;
    (void)core_buf_init(&path, reader->path, sizeof reader->path);
    core_buf_put_str(&path, core_str_from_cstr("/sys/class/net/"));
    core_buf_put_str(&path, core_str_from_cstr(card->name));
    core_buf_put_str(&path, core_str_from_cstr(file));
    length = reader->ops->read_text(reader->ctx, reader->path, into, HWNET_TEXT_BYTES);
    return (core_str_t){into, length < 0 ? 0u : (size_t)length};
}

static bool hwnet_add(hwread *reader, const kerncard_row *row, hwnet_shot *shot) {
    char text[HWNET_TEXT_BYTES];
    hwnet_card *card = &shot->card[shot->cards];
    if (shot->cards == HWNET_MAX || row->name.len >= sizeof card->name) {
        return false;
    }
    memcpy(card->name, row->name.ptr, row->name.len);
    card->in_bytes = row->in_bytes;
    card->out_bytes = row->out_bytes;
    card->real = hwnet_peek(reader, card, "/device/uevent", text).len > 0u;
    shot->cards++;
    return true;
}

static bool hwnet_rows(hwread *reader, hwnet_shot *shot) {
    core_str_t text;
    kernrows rows;
    kerncard_row row;
    bool known = hwread_file(reader, (core_str_t){NULL, 0}, "net/dev", &text);
    kerntables_open(&rows, text);
    while (known && kerntables_card(&rows, &row)) {
        known = hwnet_add(reader, &row, shot);
    }
    return known && !rows.broken;
}

static void hwnet_choose(hwnet_shot *shot) {
    uint32_t cards = shot->cards;
    bool any_real = false;
    for (uint32_t index = 0; index < cards; index++) {
        any_real = any_real || shot->card[index].real;
    }
    shot->cards = 0;
    for (uint32_t index = 0; index < cards; index++) {
        const hwnet_card *card = &shot->card[index];
        if (any_real ? card->real : strcmp(card->name, "lo") != 0) {
            shot->card[shot->cards++] = *card;
        }
    }
}

static int64_t hwnet_size(hwread *reader, const hwnet_shot *shot) {
    char text[HWNET_TEXT_BYTES];
    uint64_t megabits = 0;
    for (uint32_t index = 0; index < shot->cards; index++) {
        uint64_t speed = 0;
        if (core_parse_u64(core_str_trim(hwnet_peek(reader, &shot->card[index], "/speed", text)), &speed) && speed <= HWNET_MOST_MEGABITS) {
            megabits += speed;
        }
    }
    return megabits == 0u ? HWLINE_UNKNOWN : (int64_t)(megabits * HWNET_MEGABIT_BYTES / HWNET_KIB);
}

void hwnet_read(hwread *reader, hwnet_shot *shot) {
    memset(shot, 0, sizeof *shot);
    shot->known = hwnet_rows(reader, shot);
    hwnet_choose(shot);
    shot->size_kib = shot->known ? hwnet_size(reader, shot) : HWLINE_UNKNOWN;
}

static bool hwnet_grow(uint64_t before, uint64_t after, uint64_t *growth) {
    uint64_t more = 0;
    if (!hwparts_grown(before, after, &more) || more > INT64_MAX / HWNET_MILLE - *growth) {
        return false;
    }
    *growth += more;
    return true;
}

void hwnet_fill(const hwnet_shot *before, const hwnet_shot *after, hwline *line) {
    uint64_t in_bytes = 0;
    uint64_t out_bytes = 0;
    bool known = before->known && after->known && before->cards == after->cards && after->cards > 0u;
    for (uint32_t index = 0; known && index < after->cards; index++) {
        const hwnet_card *first = &before->card[index];
        const hwnet_card *last = &after->card[index];
        known = strcmp(first->name, last->name) == 0 && hwnet_grow(first->in_bytes, last->in_bytes, &in_bytes)
            && hwnet_grow(first->out_bytes, last->out_bytes, &out_bytes);
    }
    line->value[HWLINE_NET_SIZE_KIB] = after->size_kib;
    if (known) {
        line->value[HWLINE_NET_IN_KIB] = (int64_t)(in_bytes * HWNET_MILLE / line->span_ms / HWNET_KIB);
        line->value[HWLINE_NET_OUT_KIB] = (int64_t)(out_bytes * HWNET_MILLE / line->span_ms / HWNET_KIB);
    }
}
