#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/posting/editorial/switch_source/switch_source.h"

enum { SWITCH_SOURCE_FUZZ_POSTS = 4, SWITCH_SOURCE_FUZZ_PUBS = 4 };

typedef struct switch_source_fuzz_input {
    const uint8_t *data;
    size_t size;
} switch_source_fuzz_input;

static posting_content_state switch_source_fuzz_state;
static goes_out_facts switch_source_fuzz_goes;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static uint8_t switch_source_fuzz_get(const switch_source_fuzz_input *input, size_t offset) {
    if (input->size == 0u) return 0u;
    return input->data[offset % input->size];
}

static void switch_source_fuzz_copy(const switch_source_fuzz_input *input, size_t offset, void *dest, size_t count) {
    uint8_t *bytes = dest;
    for (size_t index = 0; index < count; index++) {
        bytes[index] = switch_source_fuzz_get(input, offset + index);
    }
}

static void switch_source_fuzz_post(const switch_source_fuzz_input *input, size_t offset, posting_content_post *post) {
    memset(post, 0, sizeof *post);
    switch_source_fuzz_copy(input, offset, post->post_id, POSTING_BOOK_ID_BYTES);
    switch_source_fuzz_copy(input, offset + 16u, post->event_id, POSTING_BOOK_ID_BYTES);
    switch_source_fuzz_copy(input, offset + 32u, post->text, POSTING_BOOK_TEXT_MAX);
    post->text_bytes = switch_source_fuzz_get(input, offset + 8224u);
    switch_source_fuzz_copy(input, offset + 8225u, &post->text_bytes, sizeof post->text_bytes);
    if (post->text_bytes > POSTING_BOOK_TEXT_MAX) post->text_bytes = POSTING_BOOK_TEXT_MAX;
    switch_source_fuzz_copy(input, offset + 8227u, &post->due_utc, sizeof post->due_utc);
    switch_source_fuzz_copy(input, offset + 8235u, &post->order, sizeof post->order);
    switch_source_fuzz_copy(input, offset + 8243u, &post->revision, sizeof post->revision);
    switch_source_fuzz_copy(input, offset + 8247u, &post->approved_hash, POSTING_BOOK_HASH_BYTES);
    switch_source_fuzz_copy(input, offset + 8279u, &post->approved_around, POSTING_BOOK_AROUND_BYTES);
    post->channel = (uint8_t)(switch_source_fuzz_get(input, offset + 8295u) % 3u);
    post->state = (uint8_t)(1u + switch_source_fuzz_get(input, offset + 8296u) % 6u);
    post->brand = switch_source_fuzz_get(input, offset + 8297u);
    post->kind = switch_source_fuzz_get(input, offset + 8298u);
    post->image_count = switch_source_fuzz_get(input, offset + 8299u);
    post->approval_form = (uint8_t)(switch_source_fuzz_get(input, offset + 8300u) % 4u);
    post->has_approval = (uint8_t)(switch_source_fuzz_get(input, offset + 8301u) & 1u);
    post->is_kept_back = (uint8_t)(switch_source_fuzz_get(input, offset + 8302u) & 1u);
    post->missed = (uint8_t)(switch_source_fuzz_get(input, offset + 8303u) & 1u);
    post->is_live = (uint8_t)(switch_source_fuzz_get(input, offset + 8304u) & 1u);
    post->used = (uint8_t)(switch_source_fuzz_get(input, offset + 8305u) & 1u);
}

static void switch_source_fuzz_pub(const switch_source_fuzz_input *input, size_t offset,
                                   const posting_content_post *post, posting_content_pub *pub) {
    memset(pub, 0, sizeof *pub);
    switch_source_fuzz_copy(input, offset, pub->pub_id, POSTING_BOOK_ID_BYTES);
    memcpy(pub->post_id, post->post_id, POSTING_BOOK_ID_BYTES);
    switch_source_fuzz_copy(input, offset + 16u, &pub->due_utc, sizeof pub->due_utc);
    switch_source_fuzz_copy(input, offset + 24u, &pub->order, sizeof pub->order);
    switch_source_fuzz_copy(input, offset + 32u, &pub->revision, sizeof pub->revision);
    pub->channel = post->channel;
    pub->mode = (uint8_t)(switch_source_fuzz_get(input, offset + 36u) % 3u);
    pub->state = (uint8_t)(switch_source_fuzz_get(input, offset + 37u) % 6u);
    pub->deletion = (uint8_t)(switch_source_fuzz_get(input, offset + 38u) % 6u);
    pub->change = (uint8_t)(switch_source_fuzz_get(input, offset + 39u) % 4u);
    pub->is_final = (uint8_t)(switch_source_fuzz_get(input, offset + 40u) & 1u);
    pub->is_closed = (uint8_t)(switch_source_fuzz_get(input, offset + 41u) & 1u);
    pub->is_call_out = (uint8_t)(switch_source_fuzz_get(input, offset + 42u) & 1u);
    pub->is_lost = (uint8_t)(switch_source_fuzz_get(input, offset + 43u) & 1u);
    pub->used = (uint8_t)(switch_source_fuzz_get(input, offset + 44u) & 1u);
}

static void switch_source_fuzz_build(const switch_source_fuzz_input *input) {
    memset(&switch_source_fuzz_state, 0, sizeof switch_source_fuzz_state);
    for (uint32_t slot = 0; slot < 3u; slot++) {
        posting_content_channel *channel = &switch_source_fuzz_state.channels[slot];
        switch_source_fuzz_copy(input, 9000u + (size_t)slot * 16u, &channel->desc, sizeof channel->desc);
        channel->has_desc = (uint8_t)(switch_source_fuzz_get(input, 9048u + slot) & 1u);
        channel->enabled = (uint8_t)(switch_source_fuzz_get(input, 9051u + slot) & 1u);
        channel->mode = (uint8_t)(switch_source_fuzz_get(input, 9054u + slot) % 3u);
        channel->desc.mode = channel->mode;
        switch_source_fuzz_copy(input, 9100u + (size_t)slot * 8u, &switch_source_fuzz_state.last_look,
                                sizeof switch_source_fuzz_state.last_look);
    }
    for (uint32_t slot = 0; slot < SWITCH_SOURCE_FUZZ_POSTS; slot++) {
        switch_source_fuzz_post(input, 100u + (size_t)slot * 8320u, &switch_source_fuzz_state.posts[slot]);
    }
    for (uint32_t slot = 0; slot < SWITCH_SOURCE_FUZZ_PUBS; slot++) {
        switch_source_fuzz_pub(input, 40000u + (size_t)slot * 64u, &switch_source_fuzz_state.posts[slot],
                               &switch_source_fuzz_state.pubs[slot]);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const switch_source_fuzz_input input = {.data = data, .size = size};
    const switch_source_facts facts = {.goes = &switch_source_fuzz_goes,
                                       .channel = (uint8_t)(switch_source_fuzz_get(&input, 6u) % 18u)};
    switch_source_fuzz_build(&input);
    switch_source_fuzz_goes = (goes_out_facts){.content = &switch_source_fuzz_state,
        .held = {.now_utc = (int64_t)switch_source_fuzz_get(&input, 5u) * 1000}};
    for (uint32_t place = 0; place < SWITCH_SOURCE_PLACES; place++) {
        switch_list_item first = {0};
        switch_list_item second = {0};
        bool has_first = switch_source_read(&facts, place, &first);
        bool has_second = switch_source_read(&facts, place, &second);
        if (has_first != has_second) __builtin_trap();
        if (memcmp(&first, &second, sizeof first) != 0) __builtin_trap();
    }
    return 0;
}
