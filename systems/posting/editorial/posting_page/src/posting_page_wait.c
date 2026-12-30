#include <string.h>

#include "lib/view/words/words.h"
#include "systems/posting/editorial/posting_page/src/posting_page_internal.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"
#include "systems/posting/shared/posting_pictures/posting_pictures.h"

void posting_page_put_night(const posting_page_wait_row *input, posting_columns_item *item) {
    const posting_content_event *event = NULL;
    int64_t start_utc = input->event_start_utc;
    if (input->has_post_id == 0u) return;
    if (input->content != NULL && input->event_id != NULL) {
        event = posting_lines_event(input->content, input->event_id);
        if (event != NULL && event->has_core != 0u) start_utc = event->start_utc;
    }
    if (start_utc <= 0) return;
    item->has_night = 1u;
    item->night = words_shown_day(start_utc, input->base_offset_s);
}

void posting_page_put_leaves(const posting_page_wait_row *input, const posting_view_buf *text_buf,
                             posting_page_room *room, posting_columns_item *item) {
    core_str_t proposed = posting_view_buf_part_of(text_buf, POSTING_PART_PROPOSED);
    posting_view_buf moment_buf = {.data = room->moment, .cap = room->moment_cap};
    if (proposed.len > 0u) {
        item->leaves_words = proposed;
        if (input->plan.kind == POSTING_WHEN_PLAN_NONE || input->plan.kind == POSTING_WHEN_PLAN_NO_TIME) return;
        item->leaves = input->plan.leaves.utc;
        return;
    }
    if (input->due_moment.utc <= 0) return;
    item->leaves = input->due_moment.utc;
    posting_when_put_time(&moment_buf, &input->due_moment);
    if (!moment_buf.overflow && moment_buf.used > 0u) item->leaves_words = (core_str_t){room->moment, moment_buf.used};
}

static void posting_page_resolve_picture(const posting_page_wait_row *input, core_str_t variant,
                                         posting_page_room *room, posting_columns_item *item) {
    posting_pictures_list list;
    posting_content_picture picture;
    if (input->content == NULL || input->event_id == NULL ||
        input->channel == 0u || input->channel > EDITORIAL_CHANNELS_MAX) {
        item->picture_state = POSTING_COLUMNS_PICTURE_UNSHOWABLE;
        return;
    }
    list = posting_content_pictures_of(input->content, input->event_id);
    picture = (posting_content_picture){.event_id = input->event_id, .channel = input->channel,
                                        .stored = posting_pictures_pick(list, variant)};
    if (posting_content_picture_out(input->content, &picture, room->picture) && room->picture->len > 0u) {
        item->picture_state = POSTING_COLUMNS_PICTURE_THERE;
        item->picture = (core_str_t){room->picture->text, room->picture->len};
        return;
    }
    item->picture_state = POSTING_COLUMNS_PICTURE_UNSHOWABLE;
}

void posting_page_put_picture(const posting_page_wait_row *input, posting_page_room *room,
                              posting_columns_item *item) {
    uint32_t count = input->image_count <= EDITORIAL_IMAGES_MAX ? input->image_count : EDITORIAL_IMAGES_MAX;
    size_t max_bytes = (size_t)count * EDITORIAL_IMAGE_NAME_BYTES;
    size_t limit = input->image_names.len < max_bytes ? input->image_names.len : max_bytes;
    item->picture_state = POSTING_COLUMNS_PICTURE_NONE;
    if (input->has_post_id == 0u || input->image_names.ptr == NULL) return;
    for (size_t start = 0u; start + EDITORIAL_IMAGE_NAME_BYTES <= limit; start += EDITORIAL_IMAGE_NAME_BYTES) {
        const char *slot = input->image_names.ptr + start;
        core_str_t variant = {.ptr = slot, .len = posting_pictures_name_bytes(slot)};
        if (variant.len == 0u) continue;
        posting_page_resolve_picture(input, variant, room, item);
        return;
    }
}

void posting_page_put_lang(const posting_page_wait_row *input, posting_page_room *room,
                           posting_columns_item *item) {
    if (input->has_post_id == 0u) return;
    if (input->lang[0] == '\0' && input->lang[1] == '\0') return;
    room->lang[0] = posting_page_upper_ascii(input->lang[0]);
    room->lang[1] = posting_page_upper_ascii(input->lang[1]);
    item->lang = (core_str_t){room->lang, POSTING_PAGE_LANG_BYTES};
}

static bool posting_page_is_step(core_str_t rest) {
    static const char *const leads[] = {
        "To post it after all, ", "Publish it there first.", "Nothing goes out for it", "Change the pictures with edit,",
        "Give the event a .jpg", "An owner sets ", "Give another picture with compose,",
        "Take the old post down first:", "If `alerts` says ", "Call edit with text set",
        "Call withdraw to close", "Call reject to close", "The post that is online stays",
        "Look at it with show,", "This channel cannot take", "If it is online, correct",
        "Wait a minute, then call waiting", "Tell the operator;", "To send it as a new post,",
        "To post it all the same, write it with compose.", "Settle that first: call resolve with ",
        "Simple is still looking whether it is online,"};
    for (size_t idx = 0u; idx < sizeof leads / sizeof leads[0]; idx++) {
        if (posting_page_said_starts(rest, leads[idx])) return true;
    }
    return false;
}

static core_str_t posting_page_refuse_step(core_str_t full) {
    static const char stop[] = ". ";
    const size_t stop_len = sizeof stop - 1u;
    for (size_t pos = 0u; pos + stop_len < full.len; pos++) {
        if (memcmp(full.ptr + pos, stop, stop_len) != 0) continue;
        const core_str_t rest = {full.ptr + pos + stop_len, full.len - pos - stop_len};
        if (posting_page_is_step(rest)) return rest;
    }
    return (core_str_t){NULL, 0u};
}

static bool posting_page_put_cannot(const posting_page_wait_row *input, posting_view_buf *buf,
                                    posting_columns_item *item) {
    posting_when_plan none = {0};
    static const char lead[] = "after approve: ";
    const size_t start = sizeof lead - 1u;
    size_t len;
    if (input->refuse_post->will.kind != APPROVAL_WORDS_CANNOT) return false;
    approval_words_put_after(buf, &input->refuse_post->will, &none);
    if (buf->overflow || buf->used <= start || memcmp(buf->data, lead, start) != 0) return false;
    len = buf->used - start;
    if (buf->data[buf->used - 1u] == '\n') len -= 1u;
    if (len == 0u) return false;
    item->needs = (core_str_t){buf->data + start, len};
    return true;
}

static bool posting_page_put_refuse(const posting_page_wait_row *input, const posting_view_buf *text_buf,
                                    posting_page_room *room, posting_columns_item *item) {
    posting_view_buf buf;
    if (input->refuse_post == NULL || input->refuse_found == NULL ||
        input->refuse_post->content == NULL || input->refuse_post->post_id == NULL) return false;
    if (text_buf->used >= room->row_text_cap) return false;
    buf = (posting_view_buf){.data = room->row_text + text_buf->used, .cap = room->row_text_cap - text_buf->used};
    if (!approval_words_refuse(&buf, input->refuse_post, "", input->refuse_found)) {
        return posting_page_put_cannot(input, &buf, item);
    }
    if (buf.overflow || buf.used == 0u) return false;
    item->needs = (core_str_t){buf.data, buf.used};
    if (item->step.len == 0u) item->step = posting_page_refuse_step(item->needs);
    return true;
}

static bool posting_page_event_missing(const posting_page_wait_row *input) {
    if (input->has_post_id == 0u || input->content == NULL || input->event_id == NULL) return false;
    if (posting_approval_has_no_event(input->event_id)) return false;
    return posting_lines_event(input->content, input->event_id) == NULL;
}

const char posting_page_missing_event_text[] = "The event of this post cannot be read here; look at the post before you decide.";

static bool posting_page_apply_missing_event(const posting_page_wait_row *input, posting_columns_item *item) {
    if (!posting_page_event_missing(input)) return false;
    if (item->can_approve == 0u && item->state != POSTING_COLUMNS_STATE_NEEDS_YES) return false;
    item->can_approve = 0u;
    if (item->needs.len > 0u) return false;
    item->needs = core_str_from_cstr(posting_page_missing_event_text);
    return true;
}

static void posting_page_put_needs(const posting_page_wait_row *input, const posting_view_buf *text_buf,
                                   posting_page_room *room, posting_columns_item *item) {
    core_str_t reason = posting_view_buf_part_of(text_buf, POSTING_PART_REASON);
    const char *fallback = posting_columns_state_waiting(item->state);
    if (reason.len > 0u) item->needs = reason;
    else (void)posting_page_put_refuse(input, text_buf, room, item);
    (void)posting_page_apply_missing_event(input, item);
    if (item->needs.len == 0u) item->needs = posting_view_buf_part_of(text_buf, POSTING_PART_ONLINE);
    if (item->needs.len == 0u && fallback != NULL) item->needs = core_str_from_cstr(fallback);
}

static void posting_page_put_words(const posting_page_wait_row *input, const posting_view_buf *text_buf,
                                   posting_page_room *room, posting_columns_waiting *dest) {
    posting_columns_item *item = &dest->item;
    core_str_t saved = posting_view_buf_part_of(text_buf, POSTING_PART_DO);
    if (input->channel_name.len > 0u || input->channel > 0u) {
        item->channel = posting_columns_channel_words(input->channel_name, input->channel,
                                                      room->channel, room->channel_cap);
    }
    if (input->step_is_general == 0u) item->step = saved;
    posting_page_put_needs(input, text_buf, room, item);
    if (item->step.len == 0u) item->step = saved;
    if (input->has_post_id != 0u && input->text.ptr != NULL && input->text.len > 0u) {
        dest->beginning = posting_columns_beginning(input->text, room->beginning, room->beginning_cap);
    }
}

void posting_page_put_ids(const posting_page_wait_row *input, posting_columns_item *item) {
    item->has_item_id = 1u;
    memcpy(item->item_id, input->item_id, EDITORIAL_ID_BYTES);
    item->has_post_id = input->has_post_id;
    if (input->has_post_id != 0u) memcpy(item->post_id, input->post_id, EDITORIAL_ID_BYTES);
    item->has_pub_id = input->has_pub_id;
    if (input->has_pub_id != 0u) memcpy(item->pub_id, input->pub_id, EDITORIAL_ID_BYTES);
}

void posting_page_put_shared_item(const posting_page_wait_row *input, const posting_view_buf *text_buf,
                                  posting_page_room *room, posting_columns_item *item) {
    posting_page_put_ids(input, item);
    item->title = input->title;
    if (input->content != NULL && input->channel >= 1u && input->channel <= EDITORIAL_CHANNELS_MAX) {
        item->test = posting_route_account_of(&input->content->places, input->channel) == EDITORIAL_ACCOUNT_TEST ? 1u : 0u;
    }
    item->can_approve = input->can_approve != 0u ? 1u : 0u;
    posting_page_put_night(input, item);
    posting_page_put_leaves(input, text_buf, room, item);
    posting_page_put_picture(input, room, item);
    posting_page_put_lang(input, room, item);
}

void posting_page_build_wait(const posting_page_wait_row *input, const posting_view_buf *text_buf,
                             posting_page_room *room, posting_columns_waiting *dest) {
    posting_columns_item *item = &dest->item;
    *dest = (posting_columns_waiting){0};
    if (input == NULL || text_buf == NULL || room == NULL) return;
    item->state = posting_page_state_of_group(input->group, input->wait_reason);
    posting_page_put_shared_item(input, text_buf, room, item);
    posting_page_put_words(input, text_buf, room, dest);
}

void posting_page_gather_and_build(const posting_page_wait_source *src, uint32_t index,
                                   posting_view_buf *text_buf, posting_columns_waiting *dest) {
    posting_page_wait_row input = {0};
    *src->room->parts = (posting_parts){0};
    src->gather(src->ctx, &src->chosen[index], &input, text_buf);
    posting_page_build_wait(&input, text_buf, src->room, dest);
}
