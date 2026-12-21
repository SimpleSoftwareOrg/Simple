#include "systems/inbox/sources/reviews_in/src/reviews_in_internal.h"

bool reviews_in_thread_hash(core_str_t review_id, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    return reviews_answer_thread_hash(review_id, out_hash);
}

bool reviews_in_sender_hash(core_str_t review_name, uint8_t out_hash[SOURCES_HASH_BYTES]) {
    return reviews_answer_sender_hash(review_name, out_hash);
}
