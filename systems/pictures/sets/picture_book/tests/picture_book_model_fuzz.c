#include <stdlib.h>
#include <string.h>

#include "systems/pictures/sets/picture_book/tests/picture_book_bench.h"

enum { MODEL_STEPS = 96, MODEL_NIGHTS = 4, MODEL_SIZES = 11, MODEL_SEEDS = 4, MODEL_NUMBERS = 128 };

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

typedef struct model_ok {
    uint32_t number;
    uint32_t seed;
    uint32_t facts;
} model_ok;

typedef struct model_place {
    uint32_t seed;
    uint32_t earlier;
    bool waived;
    model_ok given;
    model_ok before;
} model_place;

typedef struct model_night {
    model_place places[MODEL_SIZES];
    bool note;
} model_night;

typedef struct model_input {
    const uint8_t *data;
    size_t size;
    size_t used;
    uint64_t more;
} model_input;

static model_night model_nights[MODEL_NIGHTS];
static bool model_back[MODEL_NUMBERS];
static uint32_t model_last;

static void model_require(bool holds) {
    if (!holds) abort();
}

static uint32_t model_pick(model_input *input, uint32_t count) {
    uint8_t byte = 0;
    if (input->used < input->size) byte = input->data[input->used];
    input->used++;
    input->more = (input->more ^ byte) * UINT64_C(6364136223846793005) + UINT64_C(1442695040888963407);
    if (input->used <= input->size) return byte % count;
    return (uint32_t)((input->more >> 40) % count);
}

static bool model_has_place(const model_place *place) {
    return place->seed != 0 || place->waived;
}

static bool model_fits(uint32_t night, uint32_t size) {
    uint32_t held = 0;
    for (uint32_t other = 1; other < MODEL_SIZES; other++) held += model_has_place(&model_nights[night].places[other]) ? 1u : 0u;
    return model_has_place(&model_nights[night].places[size]) || held < 8u;
}

static void model_bring(model_input *input) {
    uint32_t night = model_pick(input, MODEL_NIGHTS);
    uint8_t size = (uint8_t)(1u + model_pick(input, 10));
    uint32_t seed = 1u + model_pick(input, MODEL_SEEDS);
    bool fits = model_fits(night, size);
    picture_book_bench_bring(night + 1, size, seed);
    model_place *place = &model_nights[night].places[size];
    if (!fits || place->seed == seed) return;
    if (place->seed != 0) place->earlier = place->seed;
    place->seed = seed;
    model_nights[night].note = false;
}

static void model_waive(model_input *input) {
    uint32_t night = model_pick(input, MODEL_NIGHTS);
    uint8_t size = (uint8_t)(1u + model_pick(input, 10));
    uint8_t waived = (uint8_t)model_pick(input, 2);
    bool fits = model_fits(night, size);
    picture_book_bench_waive(night + 1, size, waived);
    if (fits || waived == 0) model_nights[night].places[size].waived = waived != 0;
}

static void model_note(model_input *input) {
    uint32_t night = model_pick(input, MODEL_NIGHTS);
    bool note = model_pick(input, 2) != 0;
    picture_book_bench_note(night + 1, note ? "words" : "");
    model_nights[night].note = note;
}

static void model_apply_ok(uint32_t night, uint8_t size, model_ok given) {
    model_place *place = &model_nights[night].places[size];
    if (place->seed != given.seed) return;
    if (place->given.number != 0 && place->given.number != given.number) place->before = place->given;
    place->given = given;
}

static void model_ok_given(model_input *input) {
    static sets_ok_record records[2];
    uint32_t facts = 1u + model_pick(input, 2);
    model_last++;
    for (uint32_t index = 0; index < 2; index++) {
        uint32_t night = model_pick(input, MODEL_NIGHTS);
        records[index] = picture_book_bench_record(night + 1, facts);
        for (uint32_t count = 0; count < 3; count++) {
            uint8_t size = (uint8_t)(1u + model_pick(input, 10));
            uint32_t seed = 1u + model_pick(input, MODEL_SEEDS);
            picture_book_bench_name(&records[index], size, seed);
            model_apply_ok(night, size, (model_ok){model_last, seed, facts});
        }
    }
    picture_book_bench_ok(model_last, records, 2);
}

static void model_undo(model_input *input) {
    static const model_ok none = {0};
    uint32_t back = model_pick(input, 4) == 0 ? model_pick(input, 40) : model_pick(input, 4);
    uint32_t number = back < model_last ? model_last - back : 0;
    picture_book_bench_undo(number);
    if (number == 0 || back >= 32u || model_back[number]) return;
    model_back[number] = true;
    for (uint32_t index = 0; index < MODEL_NIGHTS * MODEL_SIZES; index++) {
        model_place *place = &model_nights[index / MODEL_SIZES].places[index % MODEL_SIZES];
        if (place->before.number == number) place->before = none;
        if (place->given.number != number) continue;
        place->given = place->before;
        place->before = none;
    }
}

static bool model_same(const uint8_t *hash, uint32_t seed) {
    uint8_t wanted[SETS_HASH_BYTES] = {0};
    if (seed != 0) picture_book_bench_hash(seed, wanted);
    return memcmp(hash, wanted, sizeof wanted) == 0;
}

static picture_book_look model_look(const model_night *night, const model_place *place) {
    if (night->note) return PICTURE_BOOK_PROBLEM;
    if (place->seed == 0) return PICTURE_BOOK_NONE;
    if (place->given.number == 0 || place->given.seed != place->seed) return PICTURE_BOOK_NEW;
    return place->given.facts == 1u ? PICTURE_BOOK_OK : PICTURE_BOOK_CHANGED;
}

static void model_check_place(const model_night *night, const model_place *want, const picture_book_place *place) {
    picture_book_asked asked = {.making = 0};
    picture_book_bench_hash(1, asked.facts);
    model_require((place != NULL) == model_has_place(want));
    model_require(picture_book_picture_state(place, night->note, &asked) == model_look(night, want));
    if (place == NULL) return;
    model_require(model_same(place->current.hash, want->seed) && model_same(place->earlier.hash, want->earlier));
    model_require(place->given.number == want->given.number && place->given_before.number == want->before.number);
    model_require(model_same(place->given.hash, want->given.seed) && (place->waived != 0) == want->waived);
}

static void model_check(void) {
    for (uint32_t night = 0; night < MODEL_NIGHTS; night++) {
        const picture_book_set *set = picture_book_bench_set(night + 1);
        model_require((set != NULL && set->note != 0) == model_nights[night].note);
        for (uint8_t size = 1; size < MODEL_SIZES; size++) {
            model_check_place(&model_nights[night], &model_nights[night].places[size], picture_book_place_of(set, size));
        }
    }
    model_require(picture_book_next_number(picture_book_bench_book()) == model_last + 1);
    model_require(picture_book_bench_book()->counts.malformed == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    model_input input = {.data = data, .size = size};
    memset(model_nights, 0, sizeof model_nights);
    memset(model_back, 0, sizeof model_back);
    model_last = 0;
    picture_book_bench_open();
    for (uint32_t step = 0; step < MODEL_STEPS; step++) {
        uint32_t choice = model_pick(&input, 6);
        if (choice <= 1u) model_bring(&input);
        if (choice == 2u) model_waive(&input);
        if (choice == 3u) model_note(&input);
        if (choice == 4u) model_ok_given(&input);
        if (choice == 5u) model_undo(&input);
    }
    model_check();
    return 0;
}
