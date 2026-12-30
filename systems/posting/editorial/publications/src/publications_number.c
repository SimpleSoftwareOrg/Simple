#include "systems/posting/editorial/publications/src/publications_glue.h"

void publications_note_number(publications_book *book, uint32_t slot, uint8_t actor, core_str_t number) {
    publications_record *record = &book->records[slot];
    record->is_number_typed = publications_typed_by(book, record, actor, number) ? 1u : 0u;
    if (record->is_number_typed != 0) record->is_number_answered = 0;
}
