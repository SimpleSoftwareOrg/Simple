#ifndef LIB_MOD_RELBOOK_CATALOG_SRC_RELBOOK_INNER_H
#define LIB_MOD_RELBOOK_CATALOG_SRC_RELBOOK_INNER_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/relbook/catalog/relbook_book.h"

__attribute__((warn_unused_result)) bool relbook_no_digest(const uint8_t *digest);
__attribute__((warn_unused_result)) relbook_row *relbook_row_of(relbook_book *book, uint32_t project, uint64_t release);
__attribute__((warn_unused_result)) relbook_project *relbook_take_project(relbook_book *book, uint32_t project);
__attribute__((warn_unused_result)) relbook_project *relbook_project_of(relbook_book *book, uint32_t project);
__attribute__((warn_unused_result)) uint32_t relbook_system_at(const relbook_book *book, uint32_t project, core_str_t name);
__attribute__((warn_unused_result)) uint32_t relbook_take_system(relbook_book *book, uint32_t project, core_str_t name);
__attribute__((warn_unused_result)) uint32_t relbook_running(const relbook_book *book, uint32_t system);
void relbook_stop_served(relbook_system *system, uint8_t result, uint8_t reason);
__attribute__((warn_unused_result)) relbook_pair *relbook_serving(relbook_system *system);
void relbook_stop_version(relbook_book *book, const release_ended *end);
__attribute__((warn_unused_result)) uint32_t relbook_live_place(const relbook_book *book, uint32_t project, uint64_t release);
__attribute__((warn_unused_result)) relbook_ended *relbook_ended_at(relbook_book *book, uint32_t project, uint64_t release);
void relbook_note_yes(relbook_book *book, uint8_t what, uint64_t number);
void relbook_add_bar(relbook_book *book, const uint8_t *digest);
__attribute__((warn_unused_result)) const relbook_step *relbook_standing(const relbook_row *row);
__attribute__((warn_unused_result)) const relbook_step *relbook_coming(const relbook_row *row);
__attribute__((warn_unused_result)) bool relbook_unless_good(const relbook_row *row);
__attribute__((warn_unused_result)) bool relbook_has_turn(const relbook_book *book, uint32_t place);
void relbook_add(uint64_t *sum, uint64_t more);

#endif
