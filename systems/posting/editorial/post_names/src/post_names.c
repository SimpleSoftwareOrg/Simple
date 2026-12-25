#include "systems/posting/editorial/post_names/post_names.h"

static bool is_removed(const posts_entry *entry) {
    if (entry->state != EDITORIAL_POST_WITHDRAWN_STATE) return false;
    return entry->reason == EDITORIAL_WITHDRAW_EVENT_REMOVED || entry->reason == EDITORIAL_WITHDRAW_EVENT_CANCELLED;
}

core_str_t post_names_title(const posting_content_state *content, const posts_entry *entry) {
    const posting_content_event *event = posting_lines_event(content, entry->event_id);
    if (event != NULL) {
        if (event->has_name == 0 || event->name_len == 0 || event->name_len > CALENDAR_TEXT_MAX) return core_str_from_cstr("(no name)");
        return (core_str_t){event->name, event->name_len};
    }
    if (is_removed(entry)) return core_str_from_cstr("(event removed)");
    if (entry->origin == EDITORIAL_ORIGIN_PERSON) return core_str_from_cstr("(written by a person)");
    return core_str_from_cstr("(event not known)");
}

void post_names_put_title(posting_view_buf *buf, const posting_content_state *content, const posts_entry *entry) {
    const core_str_t title = post_names_title(content, entry);
    posting_view_buf_plain(buf, title.ptr, title.len);
}

core_str_t post_names_channel(const drafting_state *drafting, uint8_t channel) {
    for (uint32_t slot = 0; slot < DRAFTING_CHANNELS_CAP; slot++) {
        const drafting_channel *found = &drafting->channels[slot];
        if (found->used == 0 || found->channel != channel) continue;
        if (found->name_bytes > EDITORIAL_CHANNEL_NAME_MAX) break;
        return (core_str_t){found->name, found->name_bytes};
    }
    return (core_str_t){NULL, 0};
}

post_names_list post_names_list_open(char *room, size_t bytes, const char *text) {
    post_names_list list = {.buf = {.data = room, .cap = bytes - 1u}};
    posting_view_buf_cstr(&list.buf, text);
    return list;
}

void post_names_list_add(post_names_list *list, const char *lead, const post_names_tables *tables, const posts_entry *entry) {
    const core_str_t title = post_names_title(tables->content, entry);
    const core_str_t channel = post_names_channel(tables->drafting, entry->channel);
    if (list->count == 0) posting_view_buf_cstr(&list->buf, lead);
    list->count += 1u;
    if (list->count > POST_NAMES_LIST_MAX) return;
    posting_view_buf_id(&list->buf, "- action=withdraw post_id=", entry->post_id);
    posting_view_buf_cstr(&list->buf, " channel=");
    if (channel.len > 0) posting_view_buf_plain(&list->buf, channel.ptr, channel.len);
    else posting_view_buf_u64(&list->buf, entry->channel);
    posting_view_buf_cstr(&list->buf, " title=");
    posting_view_buf_plain(&list->buf, title.ptr, title.len);
    posting_view_buf_cstr(&list->buf, "\n");
}

const char *post_names_list_end(post_names_list *list) {
    if (list->count > POST_NAMES_LIST_MAX) {
        posting_view_buf_cstr(&list->buf, "- and ");
        posting_view_buf_u64(&list->buf, list->count - POST_NAMES_LIST_MAX);
        posting_view_buf_cstr(&list->buf, " more\n");
    }
    list->buf.data[list->buf.used] = '\0';
    return list->buf.data;
}
