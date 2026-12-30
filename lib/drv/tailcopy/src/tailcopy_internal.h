#ifndef LIB_DRV_TAILCOPY_SRC_TAILCOPY_INTERNAL_H
#define LIB_DRV_TAILCOPY_SRC_TAILCOPY_INTERNAL_H

#include "lib/drv/tailcopy/tailcopy.h"

enum { TAILCOPY_BOOK_ROW = 256, TAILCOPY_BOOK_LIMIT = 8192, TAILCOPY_RING_TURN = 1024, TAILCOPY_REMOVE_TURN = 16, TAILCOPY_SUFFIX_MOST = 11 };

static const uint32_t tailcopy_gen_max = 4294967295u;

__attribute__((warn_unused_result)) static inline uint32_t tailcopy_bit(uint32_t machine) {
    return machine > 0u && machine <= LISTFRAME_MACHINES ? (1u << machine) : 0u;
}
__attribute__((warn_unused_result)) static inline core_str_t tailcopy_file_name(const tailcopy_file *file) { return (core_str_t){file->name, file->length}; }
__attribute__((warn_unused_result)) static inline core_str_t tailcopy_copy_name(const tailcopy_copy *row) { return (core_str_t){row->name, row->length}; }
__attribute__((warn_unused_result)) static inline core_str_t tailcopy_drop_name(const tailcopy_drop_row *row) { return (core_str_t){row->name, row->length}; }

__attribute__((warn_unused_result)) static inline bool tailcopy_part_dots(core_str_t part) {
    return core_str_eq(part, core_str_from_cstr(".")) || core_str_eq(part, core_str_from_cstr(".."));
}

__attribute__((warn_unused_result)) bool tailcopy_set_valid(core_str_t name);
__attribute__((warn_unused_result)) bool tailcopy_path_valid(core_str_t path);
__attribute__((warn_unused_result)) bool tailcopy_name_valid(core_str_t name);
__attribute__((warn_unused_result)) uint32_t tailcopy_name_machine(core_str_t name);
__attribute__((warn_unused_result)) bool tailcopy_name_from(core_str_t name, uint32_t machine);
__attribute__((warn_unused_result)) bool tailcopy_name_split(core_str_t name, core_str_t *set, core_str_t *path);
__attribute__((warn_unused_result)) uint32_t tailcopy_set_find(const tailcopy *copy, core_str_t set_name);
__attribute__((warn_unused_result)) uint32_t tailcopy_format_gen(char out[TAILCOPY_NAME_MOST + TAILCOPY_SUFFIX_MOST + 1], core_str_t name, uint32_t generation);
__attribute__((warn_unused_result)) tailcopy_spot tailcopy_original_spot(const tailcopy *copy, const tailcopy_file *file);
__attribute__((warn_unused_result)) tailcopy_spot tailcopy_copy_spot(const tailcopy *copy, char room[TAILCOPY_NAME_MOST + TAILCOPY_SUFFIX_MOST + 1],
                                                                     core_str_t name, uint32_t generation);

void tailcopy_hash_begin(tailcopy_hash *hash);
__attribute__((warn_unused_result)) int32_t tailcopy_hash_step(tailcopy *copy, tailcopy_hash *hash, const tailcopy_spot *spot,
                                                               unsigned char digest[LISTFRAME_DIGEST_BYTES]);
void tailcopy_hash_empty(unsigned char digest[LISTFRAME_DIGEST_BYTES]);
void tailcopy_hash_drop_file(tailcopy *copy, uint32_t index);
void tailcopy_hash_drop_copy(tailcopy *copy, uint32_t index);

__attribute__((warn_unused_result)) bool tailcopy_out(tailcopy *copy, uint32_t machine, const listframe *frame);
void tailcopy_tell(const tailcopy *copy, tailcopy_says what, core_str_t name, uint32_t machine);
void tailcopy_say_at(tailcopy *copy, uint32_t machine, core_str_t name, const listframe_tail_at *body);
void tailcopy_say_drop(tailcopy *copy, uint32_t machine, core_str_t name, listframe_drop_step step);
void tailcopy_update_where(tailcopy *copy);
__attribute__((warn_unused_result)) bool tailcopy_can_send(const tailcopy *copy, uint32_t machine);

__attribute__((warn_unused_result)) uint32_t tailcopy_file_find(const tailcopy *copy, core_str_t name);
void tailcopy_file_evict(tailcopy *copy, uint32_t index);
void tailcopy_to_asks(tailcopy *copy, uint32_t index);
void tailcopy_all_to_asks(tailcopy *copy, bool reset_gen);
void tailcopy_look_all(tailcopy *copy, uint64_t now_ms);
void tailcopy_check_late_all(tailcopy *copy, uint64_t now_ms);

void tailcopy_send_hash(tailcopy *copy, uint64_t now_ms);
void tailcopy_send_asks(tailcopy *copy, uint64_t now_ms);
void tailcopy_send_bytes(tailcopy *copy, uint64_t now_ms);
void tailcopy_take_at(tailcopy *copy, uint32_t machine, const listframe *frame, uint64_t now_ms);

void tailcopy_copy_evict_name(tailcopy *copy, core_str_t name);
void tailcopy_take_tail(tailcopy *copy, uint32_t machine, const listframe *frame, uint64_t now_ms);
void tailcopy_take_hash(tailcopy *copy);
void tailcopy_sync_all(tailcopy *copy, uint64_t now_ms);

__attribute__((warn_unused_result)) tailcopy_rc tailcopy_book_load(tailcopy *copy, uint64_t now_ms);
__attribute__((warn_unused_result)) tailcopy_rc tailcopy_book_append(tailcopy *copy, tailcopy_drop_row *row);
__attribute__((warn_unused_result)) uint32_t tailcopy_drop_find_index(const tailcopy *copy, core_str_t name);
__attribute__((warn_unused_result)) const tailcopy_drop_row *tailcopy_drop_find(const tailcopy *copy, core_str_t name);
void tailcopy_drop_turn(tailcopy *copy, uint64_t now_ms);
void tailcopy_take_drop(tailcopy *copy, uint32_t machine, const listframe *frame, uint64_t now_ms);

#endif
