#include "lib/view/drawnsigns/src/drawnsigns_internal.h"

#include "lib/fmt/jutf8/jutf8.h"

enum {
    DRAWNSIGNS_LEAD_MASK = 0x7F,
    DRAWNSIGNS_CONTROL_LAST = 0x1F,
    DRAWNSIGNS_DELETE = 0x7F,
    DRAWNSIGNS_LOOK = 0xFE0F,
    DRAWNSIGNS_JOINER = 0x200D,
    DRAWNSIGNS_KEYCAP_MARK = 0x20E3,
    DRAWNSIGNS_FLAG_BASE = 0x1F3F4,
    DRAWNSIGNS_MAX_BYTES = DRAWNSIGNS_SEQUENCE_MAX * UTF8_MAX_LENGTH,
    DRAWNSIGNS_COPY_PAD = 8,
    DRAWNSIGNS_JOINER_AND_JOINED = 2
};

typedef struct drawnsigns_cluster {
    drawnsigns_join_query query;
    size_t end;
    uint32_t points;
    bool browser;
    bool has_mod;
    bool has_join;
    bool emoji_part;
    bool has_mark;
    bool over_parts;
    uint8_t reserved[2];
} drawnsigns_cluster;

drawnsigns_code drawnsigns_decode_point(core_str_t text, size_t place) {
    if (place >= text.len) return (drawnsigns_code){0};
    const unsigned char *bytes = (const unsigned char *)text.ptr + place;
    size_t count = json_utf8_seq_len(bytes, text.len - place);
    if (count < UTF8_MULTIBYTE_MIN_LENGTH) {
        return (drawnsigns_code){.point = count == 0 ? 0 : bytes[0], .bytes = count};
    }
    uint32_t point = bytes[0] & ((uint32_t)DRAWNSIGNS_LEAD_MASK >> count);
    for (size_t index = 1; index < count; index++) {
        point = (point << UTF8_CONTINUATION_BITS) | (bytes[index] & UTF8_CONTINUATION_MASK);
    }
    return (drawnsigns_code){.point = point, .bytes = count};
}

bool drawnsigns_fonts_have(const screenframe_letters *letters, core_str_t piece) {
    char copy[DRAWNSIGNS_MAX_BYTES + DRAWNSIGNS_COPY_PAD];
    core_buf_t out;
    if (letters == NULL || !screenframe_letters_known(letters)) return false;
    if (piece.len > DRAWNSIGNS_MAX_BYTES) return false;
    if (!core_buf_init(&out, copy, sizeof copy)) return false;
    bool lost = screenframe_plain(letters, piece, &out);
    return !lost && !core_buf_overflow(&out) && core_str_eq(core_buf_str(&out), piece);
}

static bool drawnsigns_no_letters(const drawnsigns_walk *walk) {
    return walk->bundle != NULL && (walk->letters == NULL || !screenframe_letters_known(walk->letters));
}

static bool drawnsigns_is_lone_glue(uint32_t point) {
    if (point == DRAWNSIGNS_LOOK || point == DRAWNSIGNS_JOINER || point == DRAWNSIGNS_KEYCAP_MARK) return true;
    return drawnsigns_is_skin(point) || drawnsigns_is_tag(point);
}

static bool drawnsigns_is_hidden_point(core_str_t text, size_t place, drawnsigns_code code) {
    if (code.point <= DRAWNSIGNS_CONTROL_LAST || code.point == DRAWNSIGNS_DELETE) return true;
    return json_utf8_hidden((const unsigned char *)text.ptr + place, code.bytes);
}

static void drawnsigns_finish(drawnsigns_walk *walk, drawnsigns_sign *sign) {
    walk->place += sign->bytes;
    if (sign->line_break) return;
    if (walk->number < UINT32_MAX) walk->number++;
    sign->number = walk->number;
}

static void drawnsigns_set_sign(drawnsigns_sign *sign, size_t start, size_t bytes, uint32_t first) {
    *sign = (drawnsigns_sign){
        .start = start,
        .bytes = bytes,
        .first = first,
        .kind = DRAWNSIGNS_NOT_SHOWN,
        .valid = true,
    };
}

static void drawnsigns_take_break(const drawnsigns_walk *walk, drawnsigns_code first, drawnsigns_sign *sign) {
    size_t bytes = first.bytes;
    if (first.point == '\r' && walk->place + 1 < walk->text.len && walk->text.ptr[walk->place + 1] == '\n') bytes++;
    drawnsigns_set_sign(sign, walk->place, bytes, first.point);
    sign->kind = DRAWNSIGNS_FONT;
    sign->line_break = true;
}

static bool drawnsigns_take_keycap(const drawnsigns_walk *walk, drawnsigns_code first, drawnsigns_sign *sign) {
    if (!drawnsigns_is_key_base(first.point)) return false;
    drawnsigns_code second = drawnsigns_decode_point(walk->text, walk->place + first.bytes);
    if (second.bytes == 0) return false;
    size_t bytes = first.bytes + second.bytes;
    if (second.point == DRAWNSIGNS_KEYCAP_MARK) {
        drawnsigns_set_sign(sign, walk->place, bytes, first.point);
        sign->keycap = true;
        return true;
    }
    drawnsigns_code third = drawnsigns_decode_point(walk->text, walk->place + bytes);
    if (second.point != DRAWNSIGNS_LOOK || third.bytes == 0 || third.point != DRAWNSIGNS_KEYCAP_MARK) return false;
    drawnsigns_set_sign(sign, walk->place, bytes + third.bytes, first.point);
    sign->keycap = true;
    return true;
}

static uint8_t drawnsigns_flag_kind(const drawnsigns_walk *walk, size_t bytes, uint32_t first, bool browser) {
    core_str_t piece = {.ptr = walk->text.ptr + walk->place, .len = bytes};
    if (drawnsigns_fonts_have(walk->letters, piece)) return DRAWNSIGNS_FONT;
    return browser && drawnsigns_in_bundle(walk->bundle, first) ? DRAWNSIGNS_BROWSER : DRAWNSIGNS_NOT_SHOWN;
}

static bool drawnsigns_take_tag_flag(const drawnsigns_walk *walk, drawnsigns_code first, drawnsigns_sign *sign) {
    size_t flag_bytes = drawnsigns_tag_flag_bytes(walk->text, walk->place);
    if (flag_bytes == 0) return false;
    drawnsigns_set_sign(sign, walk->place, flag_bytes, first.point);
    sign->kind = drawnsigns_flag_kind(walk, flag_bytes, first.point, true);
    return true;
}

static bool drawnsigns_take_flag(const drawnsigns_walk *walk, drawnsigns_code first, drawnsigns_sign *sign) {
    if (first.point == DRAWNSIGNS_FLAG_BASE) return drawnsigns_take_tag_flag(walk, first, sign);
    if (!drawnsigns_is_regional(first.point)) return false;
    drawnsigns_code second = drawnsigns_decode_point(walk->text, walk->place + first.bytes);
    bool pair = second.bytes > 0 && drawnsigns_is_regional(second.point);
    size_t bytes = pair ? first.bytes + second.bytes : first.bytes;
    bool browser = pair && drawnsigns_in_bundle(walk->bundle, second.point);
    browser = browser && drawnsigns_table_has_flag(first.point, second.point);
    drawnsigns_set_sign(sign, walk->place, bytes, first.point);
    sign->kind = pair ? drawnsigns_flag_kind(walk, bytes, first.point, browser) : DRAWNSIGNS_NOT_SHOWN;
    return true;
}

static bool drawnsigns_take_special(const drawnsigns_walk *walk, drawnsigns_code first, drawnsigns_sign *sign) {
    if (first.point == '\n' || first.point == '\r') {
        drawnsigns_take_break(walk, first, sign);
        return true;
    }
    bool hidden = drawnsigns_is_hidden_point(walk->text, walk->place, first);
    if (hidden || drawnsigns_is_lone_glue(first.point)) {
        drawnsigns_set_sign(sign, walk->place, first.bytes, first.point);
        sign->hidden = hidden;
        return true;
    }
    return drawnsigns_take_keycap(walk, first, sign) || drawnsigns_take_flag(walk, first, sign);
}

static void drawnsigns_record_part(drawnsigns_cluster *cluster, uint32_t point) {
    if (cluster->query.part_count >= DRAWNSIGNS_JOIN_PARTS_MAX) {
        cluster->over_parts = true;
        return;
    }
    cluster->query.parts[cluster->query.part_count] = point;
    cluster->query.part_count++;
}

static void drawnsigns_record_tone(drawnsigns_cluster *cluster, uint32_t point) {
    static const uint8_t tone_bits[DRAWNSIGNS_JOIN_PARTS_MAX] = {0x01, 0x02, 0x04, 0x08};
    if (cluster->over_parts || cluster->query.part_count == 0 || cluster->query.part_count > DRAWNSIGNS_JOIN_PARTS_MAX) return;
    cluster->query.tone_mask |= tone_bits[cluster->query.part_count - 1U];
    if (cluster->query.tone_count == 0) cluster->query.first_tone = point;
    if (cluster->query.tone_count == 1) cluster->query.second_tone = point;
    if (cluster->query.tone_count < UINT8_MAX) cluster->query.tone_count++;
}

static bool drawnsigns_take_join(const drawnsigns_walk *walk, drawnsigns_code next, drawnsigns_cluster *cluster) {
    if (next.point != DRAWNSIGNS_JOINER) return false;
    const unsigned char *raw = (const unsigned char *)walk->text.ptr;
    if (!json_utf8_in_emoji(raw, walk->text.len, cluster->end)) return false;
    drawnsigns_code joined = drawnsigns_decode_point(walk->text, cluster->end + next.bytes);
    if (joined.bytes == 0) return false;
    cluster->end += next.bytes + joined.bytes;
    if (cluster->points <= DRAWNSIGNS_SEQUENCE_MAX) cluster->points += DRAWNSIGNS_JOINER_AND_JOINED;
    cluster->browser = cluster->browser && drawnsigns_in_bundle(walk->bundle, joined.point);
    cluster->has_mod = false;
    cluster->has_join = true;
    cluster->emoji_part = drawnsigns_is_emoji_base(joined.point);
    drawnsigns_record_part(cluster, joined.point);
    return true;
}

static bool drawnsigns_take_mod(const drawnsigns_walk *walk, drawnsigns_code next, drawnsigns_cluster *cluster) {
    const unsigned char *raw = (const unsigned char *)walk->text.ptr;
    if (cluster->has_mod) return false;
    bool look = next.point == DRAWNSIGNS_LOOK && json_utf8_in_emoji(raw, walk->text.len, cluster->end);
    bool skin = cluster->emoji_part && drawnsigns_is_skin(next.point);
    if (!look && !skin) return false;
    cluster->end += next.bytes;
    if (cluster->points <= DRAWNSIGNS_SEQUENCE_MAX) cluster->points++;
    cluster->has_mod = true;
    if (skin) {
        cluster->browser = cluster->browser && drawnsigns_in_bundle(walk->bundle, next.point);
        drawnsigns_record_tone(cluster, next.point);
    }
    return true;
}

static void drawnsigns_take_marks(const drawnsigns_walk *walk, drawnsigns_cluster *cluster) {
    while (cluster->end < walk->text.len) {
        drawnsigns_code next = drawnsigns_decode_point(walk->text, cluster->end);
        if (next.bytes == 0 || !drawnsigns_is_combining(next.point)) return;
        cluster->end += next.bytes;
        if (cluster->points <= DRAWNSIGNS_SEQUENCE_MAX) cluster->points++;
        cluster->has_mark = true;
    }
}

static bool drawnsigns_cluster_in_table(const drawnsigns_cluster *cluster) {
    if (cluster->over_parts) return false;
    if (cluster->has_join) return drawnsigns_table_has_join(&cluster->query);
    if (cluster->query.part_count != 1) return false;
    if (cluster->query.tone_mask == 0) return drawnsigns_table_has_single(cluster->query.parts[0]);
    if (cluster->query.tone_mask == 1 && cluster->query.tone_count == 1) {
        return drawnsigns_table_has_toned(cluster->query.parts[0]);
    }
    return false;
}

static uint8_t drawnsigns_cluster_kind(const drawnsigns_walk *walk, const drawnsigns_cluster *cluster, size_t bytes) {
    if (cluster->points > DRAWNSIGNS_SEQUENCE_MAX) return DRAWNSIGNS_NOT_SHOWN;
    core_str_t piece = {.ptr = walk->text.ptr + walk->place, .len = bytes};
    if (drawnsigns_fonts_have(walk->letters, piece)) return DRAWNSIGNS_FONT;
    if (!cluster->browser || cluster->has_mark) return DRAWNSIGNS_NOT_SHOWN;
    return drawnsigns_cluster_in_table(cluster) ? DRAWNSIGNS_BROWSER : DRAWNSIGNS_NOT_SHOWN;
}

static void drawnsigns_take_cluster(const drawnsigns_walk *walk, drawnsigns_code first, drawnsigns_sign *sign) {
    drawnsigns_cluster cluster = {
        .end = walk->place + first.bytes,
        .points = 1,
        .browser = drawnsigns_in_bundle(walk->bundle, first.point),
        .emoji_part = drawnsigns_is_emoji_base(first.point),
    };
    drawnsigns_record_part(&cluster, first.point);
    while (cluster.end < walk->text.len) {
        drawnsigns_code next = drawnsigns_decode_point(walk->text, cluster.end);
        if (next.bytes == 0) break;
        if (!drawnsigns_take_mod(walk, next, &cluster) && !drawnsigns_take_join(walk, next, &cluster)) break;
    }
    drawnsigns_take_marks(walk, &cluster);
    size_t bytes = cluster.end - walk->place;
    drawnsigns_set_sign(sign, walk->place, bytes, first.point);
    sign->kind = drawnsigns_cluster_kind(walk, &cluster, bytes);
}

void drawnsigns_walk_begin(drawnsigns_walk *walk, core_str_t text, const screenframe_letters *letters, const drawnsigns_bundle *bundle) {
    if (walk == NULL) return;
    *walk = (drawnsigns_walk){.text = text, .letters = letters, .bundle = bundle};
}

bool drawnsigns_walk_next(drawnsigns_walk *walk, drawnsigns_sign *sign) {
    if (walk == NULL || sign == NULL || walk->text.ptr == NULL || walk->place >= walk->text.len) return false;
    drawnsigns_code first = drawnsigns_decode_point(walk->text, walk->place);
    if (first.bytes == 0) {
        *sign = (drawnsigns_sign){.start = walk->place, .bytes = 1, .kind = DRAWNSIGNS_NOT_SHOWN, .valid = false};
    } else if (!drawnsigns_take_special(walk, first, sign)) {
        drawnsigns_take_cluster(walk, first, sign);
    }
    if (!sign->line_break && drawnsigns_no_letters(walk)) sign->kind = DRAWNSIGNS_NOT_SHOWN;
    drawnsigns_finish(walk, sign);
    return true;
}
