#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/landproof/landproof.h"
#include "lib/ds/landproof/src/landproof_internal.h"

landproof_row *landproof_row_of(landproof *proof, const landquestion_digest *question) {
    for (uint64_t row = 0; row < proof->count; row++) {
        if (landproof_digest_same(proof->rows[row].question.bytes, question->bytes)) return &proof->rows[row];
    }
    return NULL;
}

static landproof_row *new_row(landproof *proof, landproof_view *view) {
    if (proof->count == LANDPROOF_ROWS) {
        view->dropped = true;
        view->dropped_question = proof->rows[0].question;
        proof->count--;
        memmove(&proof->rows[0], &proof->rows[1], proof->count * sizeof proof->rows[0]);
    }
    proof->count++;
    return &proof->rows[proof->count - 1u];
}

void landproof_remember(landproof *proof, const landproof_ask *ask, landproof_word word, landproof_view *view) {
    landproof_row *row = landproof_row_of(proof, &ask->question->digest);
    if (row == NULL) row = new_row(proof, view);
    *row = (landproof_row){.question = ask->question->digest, .number = ask->number, .word = word};
}
