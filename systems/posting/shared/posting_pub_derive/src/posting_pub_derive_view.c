#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "systems/posting/shared/posting_pub_derive/posting_pub_derive.h"

core_str_t posting_pub_bounded_slice(const char *bytes, uint16_t raw_len, uint16_t cap) {
    return (core_str_t){bytes, raw_len > cap ? cap : raw_len};
}

static bool channel_comes_before(const publications_channel_view *left,
                                 const publications_channel_view *right) {
    return left->channel != right->channel ? left->channel < right->channel
                                           : left->revision < right->revision;
}

void posting_pub_insert_channel_view(publications_channel_view *out, size_t cap, size_t *written,
                                     const publications_channel_view *item) {
    size_t pos;
    if (cap == 0 || (*written == cap && !channel_comes_before(item, &out[*written - 1u]))) return;
    pos = *written < cap ? *written : cap - 1u;
    if (*written < cap) *written += 1u;
    while (pos > 0 && channel_comes_before(item, &out[pos - 1u])) {
        out[pos] = out[pos - 1u];
        pos--;
    }
    out[pos] = *item;
}

static bool unknown_comes_before(const publications_unknown_view *left,
                                 const publications_unknown_view *right) {
    return left->next_check_utc < right->next_check_utc;
}

void posting_pub_insert_unknown_view(publications_unknown_view *out, size_t cap, size_t *written,
                                     const publications_unknown_view *item) {
    size_t pos;
    if (cap == 0 || (*written == cap && !unknown_comes_before(item, &out[*written - 1u]))) return;
    pos = *written < cap ? *written : cap - 1u;
    if (*written < cap) *written += 1u;
    while (pos > 0 && unknown_comes_before(item, &out[pos - 1u])) {
        out[pos] = out[pos - 1u];
        pos--;
    }
    out[pos] = *item;
}

publications_channel_view posting_pub_channel_view_build(const publications_record *record,
                                                         const char *remote_ids, const char *urls) {
    publications_channel_view item = {0};
    memcpy(item.pub_id, record->pub_id, POSTING_PUB_DERIVE_ID_BYTES);
    item.remote_id = posting_pub_bounded_slice(remote_ids, record->remote_id_bytes,
                                               POSTING_PUB_DERIVE_REMOTE_ID_MAX);
    item.url = posting_pub_bounded_slice(urls, record->url_bytes, POSTING_PUB_DERIVE_URL_MAX);
    item.revision = record->revision;
    item.channel = record->channel;
    item.state = record->state;
    item.confirmed = record->confirmed;
    return item;
}

publications_unknown_view posting_pub_unknown_view_build(const publications_record *record) {
    publications_unknown_view item = {.record = record, .next_check_utc = record->next_check_utc,
                                      .checks_done = record->checks_done, .reason = record->reason,
                                      .channel = record->channel};
    return item;
}

const publications_channel *posting_pub_channel_of(const publications_channel *channels, uint8_t channel) {
    if (channels == NULL || channel == 0 || channel > POSTING_PUB_DERIVE_CHANNELS_MAX ||
        channels[channel - 1u].channel != channel) return NULL;
    return &channels[channel - 1u];
}

uint8_t posting_pub_outcome_class(const publications_channel *found) {
    return (found == NULL || found->has_desc == 0) ? POSTING_PUB_DERIVE_NO_CLASS : found->outcome_class;
}
