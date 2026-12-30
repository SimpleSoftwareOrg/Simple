#include <string.h>

#include "systems/posting/editorial/posting_compose/src/posting_compose_internal.h"
#include "systems/posting/editorial/posting_values/posting_values.h"

typedef enum posting_compose_ending {
    COMPOSE_ENDING_NONE = 0,
    COMPOSE_ENDING_JPEG = 1,
    COMPOSE_ENDING_PNG = 2
} posting_compose_ending;

static const char ADDRESS_RULE[] =
    "Refused: image_url must start with https://, have at most 256 characters and no spaces; give the picture's public address.\n";
static const char NO_FOLDER_RULE[] =
    "Refused: no picture folder is set; ask the owner to set image_base with posting_setup, then try again.\n";
static const char OUTSIDE_RULE[] =
    "Refused: this address is not inside the picture folder; put the picture there and give that address.\n";
static const char PLAIN_RULE[] =
    "Refused: image_url must have no ?, #, %, backslash or .. part; give the plain address of the picture file.\n";
static const char ENDING_RULE[] =
    "Refused: image_url must end in .jpg, .jpeg or .png; give the address of the finished picture file.\n";
static const char JPEG_ONLY_RULE[] =
    "Refused: this channel takes only .jpg or .jpeg pictures; save the picture as JPEG and give that address.\n";
static const char PNG_ONLY_RULE[] = "Refused: this channel takes no JPEG picture; give a .png address.\n";
static const char FULL_RULE[] =
    "Refused: too many written posts with pictures are waiting; withdraw or reject one, then try again.\n";
static const char STORE_RULE[] = "Failed: this picture cannot be stored; nothing was changed.\n";

static bool dot_part(const char *part, size_t length) {
    const core_str_t name = {part, length};
    return core_str_eq(name, core_str_from_cstr(".")) || core_str_eq(name, core_str_from_cstr(".."));
}

static bool forbidden_letter(char letter) {
    return letter == '?' || letter == '#' || letter == '%' || letter == '\\';
}

static bool plain_address(core_str_t address) {
    size_t start = 0;
    for (size_t index = 0; index <= address.len; index++) {
        if (index < address.len && forbidden_letter(address.ptr[index])) return false;
        if (index < address.len && address.ptr[index] != '/') continue;
        if (dot_part(address.ptr + start, index - start)) return false;
        start = index + 1u;
    }
    return true;
}

static bool ends_in(core_str_t name, const char *lower, const char *upper) {
    size_t width = strlen(lower);
    if (name.len <= width) return false;
    for (size_t index = 0; index < width; index++) {
        char letter = name.ptr[name.len - width + index];
        if (letter != lower[index] && letter != upper[index]) return false;
    }
    return true;
}

static core_str_t file_name(core_str_t address) {
    size_t start = address.len;
    while (start > 0 && address.ptr[start - 1u] != '/') start -= 1u;
    if (start <= sizeof "https://" - 1u) return (core_str_t){NULL, 0};
    return (core_str_t){.ptr = address.ptr + start, .len = address.len - start};
}

static posting_compose_ending ending_of(core_str_t address) {
    core_str_t name = file_name(address);
    if (ends_in(name, ".jpg", ".JPG") || ends_in(name, ".jpeg", ".JPEG")) return COMPOSE_ENDING_JPEG;
    return ends_in(name, ".png", ".PNG") ? COMPOSE_ENDING_PNG : COMPOSE_ENDING_NONE;
}

static const char *format_fault(uint16_t formats, posting_compose_ending ending) {
    if (ending == COMPOSE_ENDING_NONE) return ENDING_RULE;
    if (formats == 0 || (formats & EDITORIAL_MEDIA_ANY) != 0) return NULL;
    if (ending == COMPOSE_ENDING_PNG && (formats & EDITORIAL_MEDIA_PNG) == 0) return JPEG_ONLY_RULE;
    if (ending == COMPOSE_ENDING_JPEG && (formats & EDITORIAL_MEDIA_JPEG) == 0) return PNG_ONLY_RULE;
    return NULL;
}

static const char *address_fault(core_str_t base, core_str_t address, uint16_t formats) {
    if (!posting_pictures_address_valid(address, POSTING_PICTURES_ADDRESS_MAX)) return ADDRESS_RULE;
    if (base.len == 0) return NO_FOLDER_RULE;
    if (!posting_pictures_under_base(base, address)) return OUTSIDE_RULE;
    if (!plain_address(address)) return PLAIN_RULE;
    return format_fault(formats, ending_of(address));
}

bool posting_compose_picture_allowed(const posting_compose_run *run, core_str_t address, uint8_t channel,
                                     const uint8_t *named_post) {
    posting_content_channel *slot = &run->scratch->channel;
    const char *fault;
    if (!posting_content_channel_of(run->content, channel, slot)) memset(slot, 0, sizeof *slot);
    fault = address_fault(posting_content_image_base(run->content), address, slot->desc.media_formats);
    if (fault == NULL) return true;
    posting_compose_answer answer = {.words = core_str_from_cstr(fault), .post_id = named_post,
                                     .audit_outcome = POSTING_AUDIT_REFUSED, .reason = POSTING_REASON_BAD_ARGS};
    posting_compose_answer_call(run, &answer);
    return false;
}

static void build_row(posting_compose_scratch *room, const uint8_t event_id[EDITORIAL_ID_BYTES], core_str_t address) {
    static const char name[POSTING_COMPOSE_NAME_BYTES] = {'p', 'o', 's', 't', 'e', 'r'};
    memset(&room->picture, 0, sizeof room->picture);
    memset(&room->picture_set, 0, sizeof room->picture_set);
    memcpy(room->picture_set.event_id, event_id, EDITORIAL_ID_BYTES);
    room->picture_set.count = 1u;
    room->picture.var_len = POSTING_COMPOSE_NAME_BYTES;
    memcpy(room->picture.variant, name, sizeof name);
    if (!posting_values_narrow_u16(address.len, &room->picture.url_len)) return;
    if (address.len <= sizeof room->picture.url) memcpy(room->picture.url, address.ptr, address.len);
}

bool posting_compose_picture_ready(const posting_compose_run *run, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                   core_str_t address) {
    posting_compose_scratch *room = run->scratch;
    ev_bytes tail = {.bytes = (const unsigned char *)&room->picture, .len = sizeof room->picture};
    posting_pictures_why stored;
    posting_pictures_why posted;
    build_row(room, event_id, address);
    stored = posting_content_pictures_check(run->content, &room->picture_set, tail);
    posted = posts_pictures_check(run->posts, &room->picture_set, tail);
    if (stored == POSTING_PICTURES_OK && posted == POSTING_PICTURES_OK) return true;
    if (stored == POSTING_PICTURES_FULL || posted == POSTING_PICTURES_FULL) {
        posting_compose_refuse(run, POSTING_AUDIT_REFUSED, POSTING_REASON_POSTS_FULL, FULL_RULE);
        return false;
    }
    posting_compose_refuse(run, POSTING_AUDIT_REFUSED, POSTING_REASON_BAD_RULE, STORE_RULE);
    return false;
}

bool posting_compose_store_picture(const posting_compose_run *run) {
    const posting_compose_scratch *room = run->scratch;
    unsigned char *tail = posting_compose_emit_images(run->out, &room->picture_set, sizeof room->picture);
    if (tail == NULL) return false;
    memcpy(tail, &room->picture, sizeof room->picture);
    ev_commit(run->out);
    return true;
}
