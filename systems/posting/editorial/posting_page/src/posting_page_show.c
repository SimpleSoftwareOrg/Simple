#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/view/face/face_words.h"
#include "systems/posting/editorial/posting_page/src/posting_page_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_pictures/posting_pictures.h"

uint8_t posting_page_state_of_pub(uint8_t pub_state) {
    if (pub_state == EDITORIAL_PUB_DUE_STATE) return POSTING_COLUMNS_STATE_PLANNED;
    if (pub_state == EDITORIAL_PUB_IN_FLIGHT_STATE) return POSTING_COLUMNS_STATE_SENDING;
    if (pub_state == EDITORIAL_PUB_LIVE_STATE) return POSTING_COLUMNS_STATE_POSTED;
    if (pub_state == EDITORIAL_PUB_FAILED_STATE) return POSTING_COLUMNS_STATE_NOT_SENT;
    if (pub_state == EDITORIAL_PUB_UNKNOWN_STATE) return POSTING_COLUMNS_STATE_NOT_SURE;
    if (pub_state == EDITORIAL_PUB_WAITS_PERSON_STATE) return POSTING_COLUMNS_STATE_BY_HAND;
    return POSTING_COLUMNS_STATE_NONE;
}

uint8_t posting_page_state_of_post(uint8_t post_state, size_t text_len) {
    if (post_state == EDITORIAL_POST_DRAFT) {
        return text_len == 0u ? POSTING_COLUMNS_STATE_NO_TEXT : POSTING_COLUMNS_STATE_NEEDS_YES;
    }
    if (post_state == EDITORIAL_POST_STALE_STATE) return POSTING_COLUMNS_STATE_TEXT_OLD;
    if (post_state == EDITORIAL_POST_APPROVED_STATE) return POSTING_COLUMNS_STATE_NO_TIME_YET;
    if (post_state == EDITORIAL_POST_SCHEDULED_STATE) return POSTING_COLUMNS_STATE_PLANNED;
    if (post_state == EDITORIAL_POST_REJECTED_STATE) return POSTING_COLUMNS_STATE_TAKEN_BACK;
    if (post_state == EDITORIAL_POST_WITHDRAWN_STATE) return POSTING_COLUMNS_STATE_TAKEN_BACK;
    return POSTING_COLUMNS_STATE_NONE;
}

static uint8_t posting_page_show_state(const posting_page_show_input *input) {
    uint8_t state = posting_columns_state_of_group(input->base.group);
    if (state != POSTING_COLUMNS_STATE_NONE) return state;
    state = posting_page_state_of_pub(input->pub_state);
    if (state != POSTING_COLUMNS_STATE_NONE) return state;
    return posting_page_state_of_post(input->post_state, input->base.text.len);
}

static uint8_t posting_page_deed_of(uint8_t will_kind) {
    if (will_kind == APPROVAL_WORDS_GOES_OUT || will_kind == APPROVAL_WORDS_NEEDS_SCHEDULE) {
        return POSTING_COLUMNS_DEED_NEW;
    }
    if (will_kind == APPROVAL_WORDS_CHANGES) return POSTING_COLUMNS_DEED_CHANGE;
    if (will_kind == APPROVAL_WORDS_DOES_NOTHING) return POSTING_COLUMNS_DEED_WAIT;
    return POSTING_COLUMNS_DEED_NONE;
}

static core_str_t posting_page_ticket_name(const posting_page_ticket *ticket, size_t place, core_buf_t *fallback) {
    if (ticket->name_en.ptr != NULL && ticket->name_en.len > 0u) return ticket->name_en;
    if (ticket->name_bg.ptr != NULL && ticket->name_bg.len > 0u) return ticket->name_bg;
    core_buf_put_str(fallback, core_str_from_cstr("Ticket "));
    core_buf_put_u64(fallback, (uint64_t)place);
    return core_buf_str(fallback);
}

static core_str_t posting_page_format_ticket(const posting_page_ticket *ticket, size_t place,
                                             int32_t base_offset_s, posting_page_show_room *room) {
    char numbered[24];
    core_buf_t num_buf;
    core_buf_t out;
    face_words words = {.base_offset_s = base_offset_s};
    int64_t cents = ticket->price < 0 ? 0 : ticket->price;
    (void)core_buf_init(&num_buf, numbered, sizeof numbered);
    (void)core_buf_init(&out, room->ticket, room->ticket_cap);
    core_buf_put_str(&out, posting_page_ticket_name(ticket, place, &num_buf));
    core_buf_put_char(&out, ' ');
    core_buf_put_str(&out, face_words_money(&words, cents));
    if (ticket->per_couple != 0u) core_buf_put_str(&out, core_str_from_cstr(" for two"));
    return out.overflow ? (core_str_t){NULL, 0u} : core_buf_str(&out);
}

static size_t posting_page_more_bytes(size_t used, uint32_t remaining) {
    char suffix[24];
    core_buf_t buf;
    (void)core_buf_init(&buf, suffix, sizeof suffix);
    if (used > 0u) core_buf_put_str(&buf, core_str_from_cstr("; "));
    core_buf_put_str(&buf, core_str_from_cstr("and "));
    core_buf_put_u64(&buf, (uint64_t)remaining);
    core_buf_put_str(&buf, core_str_from_cstr(" more"));
    return core_buf_str(&buf).len;
}

static void posting_page_put_more_tickets(core_buf_t *out, uint32_t remaining) {
    if (out->len > 0u) core_buf_put_str(out, core_str_from_cstr("; "));
    core_buf_put_str(out, core_str_from_cstr("and "));
    core_buf_put_u64(out, (uint64_t)remaining);
    core_buf_put_str(out, core_str_from_cstr(" more"));
}

static bool posting_page_append_ticket(const posting_page_show_input *input, uint32_t index,
                                       posting_page_show_room *room, core_buf_t *out) {
    uint32_t total = input->ticket_count <= POSTING_PAGE_TICKETS_MAX ? input->ticket_count : POSTING_PAGE_TICKETS_MAX;
    posting_page_ticket local_ticket = {0};
    const posting_page_ticket *ticket = &local_ticket;
    core_str_t one;
    size_t sep = out->len > 0u ? 2u : 0u;
    size_t keep = 0u;
    if (room->get_ticket != NULL) room->get_ticket(room->place_ctx, index, &local_ticket);
    else if (input->tickets != NULL) ticket = &input->tickets[index];
    one = posting_page_format_ticket(ticket, (size_t)index + 1u, input->base.base_offset_s, room);
    if (index + 1u < total) keep = posting_page_more_bytes(out->len + sep + one.len, total - index - 1u);
    if (one.len == 0u || sep + one.len + keep > room->prices_cap - out->len) return false;
    if (sep > 0u) core_buf_put_str(out, core_str_from_cstr("; "));
    core_buf_put_str(out, one);
    return true;
}

static core_str_t posting_page_build_prices(const posting_page_show_input *input, posting_page_show_room *room) {
    core_buf_t out;
    uint32_t total = input->ticket_count <= POSTING_PAGE_TICKETS_MAX ? input->ticket_count : POSTING_PAGE_TICKETS_MAX;
    uint32_t written = 0u;
    if (input->has_event == 0u || (input->tickets == NULL && room->get_ticket == NULL) || total == 0u) {
        return (core_str_t){NULL, 0u};
    }
    (void)core_buf_init(&out, room->prices, room->prices_cap);
    for (uint32_t index = 0u; index < total; index++) {
        if (!posting_page_append_ticket(input, index, room, &out)) break;
        written += 1u;
    }
    if (written < total) posting_page_put_more_tickets(&out, total - written);
    return out.overflow ? (core_str_t){NULL, 0u} : core_buf_str(&out);
}

static uint32_t posting_page_twice_unread(uint32_t twice) {
    uint32_t unread = 0u;
    if ((twice & (1u << (uint32_t)POSTING_PART_PLACE)) != 0u) unread |= POSTING_COLUMNS_UNREAD_GOES_TO;
    if ((twice & (1u << (uint32_t)POSTING_PART_PROPOSED)) != 0u) unread |= POSTING_COLUMNS_UNREAD_LEAVES;
    if ((twice & (1u << (uint32_t)POSTING_PART_BUTTON)) != 0u) unread |= POSTING_COLUMNS_UNREAD_BUTTON;
    if ((twice & (1u << (uint32_t)POSTING_PART_AFTER)) != 0u) unread |= POSTING_COLUMNS_UNREAD_DEED;
    if ((twice & (1u << (uint32_t)POSTING_PART_HASH)) != 0u) unread |= POSTING_COLUMNS_UNREAD_HASH;
    return unread;
}

static uint32_t posting_page_show_unread(const posting_page_show_input *input, const posting_view_buf *sheet,
                                         const posting_columns_show *show) {
    uint32_t unread = 0u;
    if (sheet->overflow) {
        unread |= POSTING_COLUMNS_UNREAD_GOES_TO | POSTING_COLUMNS_UNREAD_LEAVES | POSTING_COLUMNS_UNREAD_BUTTON |
                  POSTING_COLUMNS_UNREAD_DEED | POSTING_COLUMNS_UNREAD_HASH | POSTING_COLUMNS_UNREAD_SENTENCE;
    }
    if (sheet->parts != NULL) unread |= posting_page_twice_unread(sheet->parts->twice);
    if (input->has_event == 0u && !posting_approval_has_no_event(input->base.event_id)) {
        unread |= POSTING_COLUMNS_UNREAD_TITLE | POSTING_COLUMNS_UNREAD_DAY |
                  POSTING_COLUMNS_UNREAD_STARTS | POSTING_COLUMNS_UNREAD_PRICES;
    }
    if (input->raw_image_count > POSTING_PAGE_PICTURES_MAX) unread |= POSTING_COLUMNS_UNREAD_PICTURES;
    if (input->base.text.ptr != NULL && input->base.text.len > POSTING_COLUMNS_TEXT_MAX_BYTES) {
        unread |= POSTING_COLUMNS_UNREAD_TEXT;
    }
    if (input->base.can_approve != 0u && show->hash.len != POSTING_COLUMNS_HASH_MAX_BYTES) {
        unread |= POSTING_COLUMNS_UNREAD_HASH;
    }
    return unread;
}

static void posting_page_put_sheet_parts(const posting_view_buf *sheet, posting_columns_show *show) {
    show->state_says = posting_view_buf_part_of(sheet, POSTING_PART_STATE);
    show->item.needs = posting_view_buf_part_of(sheet, POSTING_PART_REASON);
    show->item.step = posting_view_buf_part_of(sheet, POSTING_PART_DO);
    show->goes_to = posting_view_buf_part_of(sheet, POSTING_PART_PLACE);
    show->button = posting_view_buf_part_of(sheet, POSTING_PART_BUTTON);
    show->deed_words = posting_view_buf_part_of(sheet, POSTING_PART_AFTER);
    show->written = posting_view_buf_part_of(sheet, POSTING_PART_WRITTEN);
    show->hash = posting_view_buf_part_of(sheet, POSTING_PART_HASH);
}

static void posting_page_copy_pic_addr(posting_page_show_room *room, uint32_t slot,
                                       const posting_route_address *addr, posting_columns_picture *dest) {
    char *dst = room->pic_addr + (size_t)slot * room->pic_addr_cap;
    if (addr->len == 0u || addr->len > room->pic_addr_cap) return;
    memcpy(dst, addr->text, addr->len);
    dest->picture = (core_str_t){dst, addr->len};
}

static void posting_page_resolve_pic_addr(const posting_page_show_input *input, uint32_t slot,
                                          posting_page_show_room *room, posting_columns_picture *dest) {
    posting_pictures_list list;
    posting_content_picture ask;
    posting_route_address *addr = room->work != NULL ? &room->work->pic_temp : room->wait.picture;
    if (input->base.content == NULL || input->base.event_id == NULL) return;
    if (input->base.channel < 1u || input->base.channel > EDITORIAL_CHANNELS_MAX) return;
    list = posting_content_pictures_of(input->base.content, input->base.event_id);
    ask = (posting_content_picture){.event_id = input->base.event_id, .channel = input->base.channel,
                                    .stored = posting_pictures_pick(list, dest->name)};
    if (posting_content_picture_out(input->base.content, &ask, addr)) {
        posting_page_copy_pic_addr(room, slot, addr, dest);
    }
}

static bool posting_page_build_one_picture(const posting_page_show_input *input, uint32_t slot,
                                           posting_page_show_room *room, posting_columns_picture *dest) {
    static const uint8_t pic_tags[POSTING_PAGE_PICTURES_MAX] = {1u, 2u, 3u, 4u};
    size_t start = (size_t)slot * EDITORIAL_IMAGE_NAME_BYTES;
    size_t max_bytes = (size_t)POSTING_PAGE_PICTURES_MAX * EDITORIAL_IMAGE_NAME_BYTES;
    size_t limit = input->base.image_names.len < max_bytes ? input->base.image_names.len : max_bytes;
    core_str_t variant;
    if (slot >= POSTING_PAGE_PICTURES_MAX || input->base.image_names.ptr == NULL) return false;
    if (start + EDITORIAL_IMAGE_NAME_BYTES > limit) return false;
    variant = (core_str_t){.ptr = input->base.image_names.ptr + start,
                           .len = posting_pictures_name_bytes(input->base.image_names.ptr + start)};
    if (variant.len == 0u) return false;
    *dest = (posting_columns_picture){.has_item_id = 1u, .name = variant};
    memcpy(dest->item_id, input->base.post_id, EDITORIAL_ID_BYTES);
    dest->item_id[EDITORIAL_ID_BYTES - 1u] ^= pic_tags[slot];
    posting_page_resolve_pic_addr(input, slot, room, dest);
    return true;
}

static void posting_page_build_one_place(const posting_page_show_input *input, uint32_t index,
                                         posting_page_show_room *room, posting_columns_place *dest) {
    posting_page_show_place local_place = {0};
    const posting_page_show_place *src = &local_place;
    uint8_t state;
    char *chan_dst = room->place_chan + (size_t)index * room->place_chan_cap;
    if (room->get_place != NULL) room->get_place(room->place_ctx, index, &local_place);
    else if (input->places != NULL) src = &input->places[index];
    state = posting_columns_state_of_group(src->group);
    *dest = (posting_columns_place){.has_item_id = 1u, .since = src->since,
                                    .address = src->address, .version = src->version};
    memcpy(dest->item_id, src->pub_id, EDITORIAL_ID_BYTES);
    dest->state = state != POSTING_COLUMNS_STATE_NONE ? state : posting_page_state_of_pub(src->pub_state);
    if (src->channel_name.len > 0u || src->channel > 0u) {
        dest->channel = posting_columns_channel_words(src->channel_name, src->channel, chan_dst, room->place_chan_cap);
    }
}

static const posting_content_channel *posting_page_known_channel(const posting_page_show_input *input) {
    const posting_content_state *content = input->base.content;
    uint8_t channel = input->base.channel;
    const posting_content_channel *chan;
    if (content == NULL || channel == 0u || channel > EDITORIAL_CHANNELS_MAX) return NULL;
    chan = &content->channels[channel - 1u];
    return chan->has_desc == 0u && chan->has_set == 0u ? NULL : chan;
}

static bool posting_page_is_channel_off(const posting_page_show_input *input) {
    if (input->switched_off != 0u) return true;
    return posting_route_account_of(&input->base.content->places, input->base.channel) == EDITORIAL_ACCOUNT_TEST;
}

static uint8_t posting_page_channel_state_of(const posting_page_show_input *input) {
    const posting_content_channel *chan = posting_page_known_channel(input);
    if (chan == NULL) return 0u;
    if (chan->enabled == 0u || input->pub_disabled != 0u) return POSTING_COLUMNS_CHANNEL_DISABLED;
    if (posting_content_by_hand(input->base.content, input->base.channel)) return POSTING_COLUMNS_CHANNEL_BY_HAND;
    if (input->pub_stopped != 0u) return POSTING_COLUMNS_CHANNEL_STOPPED;
    return posting_page_is_channel_off(input) ? POSTING_COLUMNS_CHANNEL_OFF : POSTING_COLUMNS_CHANNEL_ON;
}

static uint8_t posting_page_can_delete_of(const posting_page_show_input *input) {
    const posting_content_state *content = input->base.content;
    uint8_t channel = input->base.channel;
    const posting_content_channel *chan;
    if (content == NULL || channel == 0u || channel > EDITORIAL_CHANNELS_MAX) return 0u;
    chan = &content->channels[channel - 1u];
    return chan->has_desc != 0u && (chan->desc.flags & EDITORIAL_CHAN_CAN_DELETE) != 0u ? 1u : 0u;
}

static void posting_page_put_show_event(const posting_page_show_input *input, posting_page_show_room *room,
                                        posting_columns_show *show) {
    if (input->base.event_id != NULL) {
        show->has_event_id = 1u;
        memcpy(show->event_id, input->base.event_id, EDITORIAL_ID_BYTES);
    }
    show->revision = input->revision;
    if (input->has_event == 0u) return;
    show->has_day = input->has_day;
    show->day = input->day;
    show->starts = input->base.event_start_utc;
    show->ends = input->event_end_utc;
    show->prices = posting_page_build_prices(input, room);
}

static void posting_page_put_show_body(const posting_page_show_input *input, const posting_view_buf *sheet,
                                       posting_page_show_room *room, posting_columns_show *show) {
    posting_page_put_show_event(input, room, show);
    posting_page_put_sheet_parts(sheet, show);
    show->deed = posting_page_deed_of(input->deed_kind);
    show->text = input->base.text;
    show->channel_state = posting_page_channel_state_of(input);
    show->can_delete = posting_page_can_delete_of(input);
    show->unread = posting_page_show_unread(input, sheet, show);
}

static void posting_page_set_show_counts(const posting_page_show_input *input, posting_page_show_room *room) {
    uint32_t count = input->place_count <= POSTING_PAGE_PLACES_MAX ? input->place_count : POSTING_PAGE_PLACES_MAX;
    room->picture_count = input->base.image_count <= POSTING_PAGE_PICTURES_MAX
                              ? input->base.image_count : POSTING_PAGE_PICTURES_MAX;
    room->place_count = count;
    room->place_total = input->place_total >= count ? input->place_total : count;
}

void posting_page_build_show(const posting_page_show_input *input, const posting_view_buf *sheet,
                             posting_page_show_room *room, posting_columns_show *dest) {
    if (room == NULL || dest == NULL) return;
    *dest = (posting_columns_show){0};
    room->picture_count = 0u;
    room->place_count = 0u;
    room->place_total = 0u;
    if (input == NULL || sheet == NULL) return;
    posting_page_set_show_counts(input, room);
    dest->item.state = posting_page_show_state(input);
    posting_page_put_shared_item(&input->base, sheet, &room->wait, &dest->item);
    if (input->base.channel_name.len > 0u || input->base.channel > 0u) {
        dest->item.channel = posting_columns_channel_words(input->base.channel_name, input->base.channel,
                                                           room->wait.channel, room->wait.channel_cap);
    }
    posting_page_put_show_body(input, sheet, room, dest);
}

static bool posting_page_place_fits(const rows *builder, const posting_columns_place *place, uint32_t reserve) {
    rows measure = {.capacity = ROWS_TAIL_MAX, .counting = true};
    posting_columns_put_place(&measure, place);
    if (measure.overflow || reserve > ROWS_TAIL_MAX) return false;
    if (measure.used > ROWS_TAIL_MAX - reserve) return false;
    return builder->used <= ROWS_TAIL_MAX - reserve - measure.used;
}

static bool posting_page_picture_fits(const rows *builder, const posting_columns_picture *picture) {
    rows measure = {.capacity = ROWS_TAIL_MAX, .counting = true};
    posting_columns_put_picture(&measure, picture);
    if (measure.overflow || measure.used > ROWS_TAIL_MAX) return false;
    return builder->used <= ROWS_TAIL_MAX - measure.used;
}

static bool posting_page_fill_one_picture(rows *builder, const posting_page_show_source *src, uint32_t slot) {
    posting_columns_picture pic;
    if (!posting_page_build_one_picture(src->input, slot, src->room, &pic)) return true;
    if (!posting_page_picture_fits(builder, &pic)) return false;
    posting_columns_put_picture(builder, &pic);
    return true;
}

static bool posting_page_fill_one_place(rows *builder, const posting_page_show_source *src, uint32_t index) {
    posting_columns_place place;
    uint32_t reserve = src->room->place_total > index + 1u ? POSTING_PAGE_REST_BYTES : 0u;
    posting_page_build_one_place(src->input, index, src->room, &place);
    if (!posting_page_place_fits(builder, &place, reserve)) return false;
    posting_columns_put_place(builder, &place);
    return true;
}

void posting_page_fill_pictures_and_places(rows *builder, const posting_page_show_source *src) {
    uint32_t written = 0u;
    for (uint32_t slot = 0u; slot < src->room->picture_count; slot++) {
        if (!posting_page_fill_one_picture(builder, src, slot)) break;
    }
    for (uint32_t index = 0u; index < src->room->place_count; index++) {
        if (!posting_page_fill_one_place(builder, src, index)) break;
        written += 1u;
    }
    if (src->room->place_total > written) {
        rows_rest(builder, POSTING_COLUMNS_SHAPE_PLACE, src->room->place_total - written);
    }
}

void posting_page_build_show_pics(const posting_page_show_input *input, posting_page_show_room *room,
                                  posting_columns_picture *pics, uint32_t *count) {
    uint32_t built = 0u;
    for (uint32_t slot = 0u; slot < room->picture_count; slot++) {
        if (posting_page_build_one_picture(input, slot, room, &pics[built])) {
            built += 1u;
        }
    }
    *count = built;
}

static bool posting_page_attach_place_says(const posting_view_buf *sheet, uint32_t span_count,
                                           uint32_t index, posting_page_show_work *work) {
    const posting_page_said_pub_span *spans = work->pub_spans;
    posting_columns_place *place = &work->places[index];
    posting_page_said_buf dest = {.data = work->place_says[index], .cap = sizeof work->place_says[index]};
    for (uint32_t slot = 0u; slot < span_count; slot++) {
        core_str_t line;
        if (spans[slot].valid == 0u || spans[slot].revision != place->version) continue;
        if (memcmp(spans[slot].pub_id, place->item_id, EDITORIAL_ID_BYTES) != 0) continue;
        line = (core_str_t){sheet->data + spans[slot].start, spans[slot].end - spans[slot].start};
        if (!posting_page_said_place_says(line, place->address, &dest)) return false;
        place->says = (core_str_t){dest.data, dest.used};
        return true;
    }
    return false;
}

void posting_page_build_show_places(const posting_page_show_input *input, const posting_view_buf *sheet,
                                    posting_page_show_room *room) {
    posting_page_show_work *work = room->work;
    uint32_t span_count = posting_page_said_index_pubs(sheet, work->pub_spans, POSTING_PAGE_PLACES_MAX);
    for (uint32_t index = 0u; index < room->place_count; index++) {
        posting_page_build_one_place(input, index, room, &work->places[index]);
        work->place_says_ok[index] = posting_page_attach_place_says(sheet, span_count, index, work) ? 1u : 0u;
    }
}

void posting_page_fill_show_no_work(rows *builder, const posting_page_show_source *src) {
    posting_columns_show built;
    posting_page_build_show(src->input, src->sheet, src->room, &built);
    if (posting_page_measure_show(&built) > ROWS_TAIL_MAX) {
        built.text = (core_str_t){NULL, 0u};
        built.unread |= POSTING_COLUMNS_UNREAD_TEXT;
    }
    built.unread |= POSTING_COLUMNS_UNREAD_SENTENCE;
    posting_columns_put_show(builder, &built);
    posting_page_fill_pictures_and_places(builder, src);
}
