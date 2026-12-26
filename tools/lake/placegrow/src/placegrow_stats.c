#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "tools/lake/placegrow/src/placegrow_internal.h"

enum { PERCENT = 100, RESULT_MEAN = 0, RESULT_NINETY = 1, RESULT_SHORT_NINETY = 3, RESULT_LONGEST_WAIT = 4, RESULT_ENDED = 5, RESULT_STOPPED = 6 };

_Static_assert(offsetof(placesim_result, mean_ms) == RESULT_MEAN * sizeof(uint64_t), "mean index");
_Static_assert(offsetof(placesim_result, ninety_ms) == RESULT_NINETY * sizeof(uint64_t), "ninety index");
_Static_assert(offsetof(placesim_result, short_ninety_ms) == RESULT_SHORT_NINETY * sizeof(uint64_t), "short ninety index");
_Static_assert(offsetof(placesim_result, longest_wait_ms) == RESULT_LONGEST_WAIT * sizeof(uint64_t), "longest wait index");
_Static_assert(offsetof(placesim_result, ended) == RESULT_ENDED * sizeof(uint64_t), "ended index");
_Static_assert(offsetof(placesim_result, stopped) == RESULT_STOPPED * sizeof(uint64_t), "stopped index");

static const uint32_t load_copies[PLACEGROW_LOADS] = {1, 2, 3, 4, 6};

uint32_t placegrow_load_at(uint32_t index) {
    return load_copies[index];
}

void placegrow_keep_answers(const placereplay *replay, uint64_t *answers) {
    for (uint32_t job = 0; job < replay->count; job++) {
        answers[job] = replay->sim.jobs[job].ended ? replay->sim.jobs[job].answer_ms : PLACEGROW_NO_ANSWER;
    }
}

static uint64_t short_mean(const placereplay *replay) {
    uint64_t sum = 0;
    uint64_t count = 0;
    for (uint32_t job = 0; job < replay->count; job++) {
        if (!replay->sim.jobs[job].ended || replay->jobs[job].truth.run_ms >= PLACESIM_SHORT_MS) continue;
        sum += replay->sim.jobs[job].answer_ms;
        count++;
    }
    return count == 0 ? 0 : sum / count;
}

static void put_shared_means(const placereplay *replay, const uint64_t *today_answers, placegrow_sample *sample) {
    uint64_t before = 0;
    uint64_t after = 0;
    uint64_t count = 0;
    for (uint32_t job = 0; job < replay->count; job++) {
        if (!replay->sim.jobs[job].ended || today_answers[job] == PLACEGROW_NO_ANSWER) continue;
        before += today_answers[job];
        after += replay->sim.jobs[job].answer_ms;
        count++;
    }
    if (count == 0) return;
    sample->figures[PLACEGROW_BEFORE] = before / count;
    sample->figures[PLACEGROW_AFTER] = after / count;
}

placegrow_sample placegrow_sample_of(const placereplay *replay, const placereplay_total *total, const uint64_t *today_answers) {
    placegrow_sample sample = {{0}};
    sample.figures[PLACEGROW_MEAN] = total->figures[RESULT_MEAN];
    sample.figures[PLACEGROW_NINETY] = total->figures[RESULT_NINETY];
    sample.figures[PLACEGROW_SHORT_MEAN] = short_mean(replay);
    sample.figures[PLACEGROW_SHORT_NINETY] = total->figures[RESULT_SHORT_NINETY];
    sample.figures[PLACEGROW_LONGEST_WAIT] = total->figures[RESULT_LONGEST_WAIT];
    sample.figures[PLACEGROW_STOPPED] = total->figures[RESULT_STOPPED];
    sample.figures[PLACEGROW_NOT_ENDED] = replay->count - total->figures[RESULT_ENDED];
    sample.figures[PLACEGROW_ENDED] = total->figures[RESULT_ENDED];
    put_shared_means(replay, today_answers, &sample);
    return sample;
}

void placegrow_sum_add(placegrow_sum *sum, const placegrow_sample *sample, uint32_t seeds) {
    for (uint32_t index = 0; index < PLACEGROW_FIGURES; index++) {
        sum->whole[index] += sample->figures[index] / seeds;
        sum->rest[index] += sample->figures[index] % seeds;
        if (sum->rest[index] < seeds) continue;
        sum->whole[index]++;
        sum->rest[index] -= seeds;
    }
}

static uint64_t mean_up(const placegrow_sum *sum, placegrow_figure figure) {
    return sum->rest[figure] == 0 ? sum->whole[figure] : sum->whole[figure] + 1u;
}

static uint64_t sum_or_cap(const placegrow_sum *sum, placegrow_figure figure, uint32_t seeds) {
    uint64_t limit_whole = UINT64_MAX / seeds;
    uint64_t limit_rest = UINT64_MAX % seeds;
    uint64_t whole = sum->whole[figure];
    if (whole > limit_whole || (whole == limit_whole && sum->rest[figure] > limit_rest)) return UINT64_MAX;
    return whole * seeds + sum->rest[figure];
}

void placegrow_sum_finish(const placegrow_sum *sum, uint32_t seeds, placegrow_row *row) {
    *row = (placegrow_row){.mean_ms = mean_up(sum, PLACEGROW_MEAN),
                           .ninety_ms = mean_up(sum, PLACEGROW_NINETY),
                           .short_mean_ms = mean_up(sum, PLACEGROW_SHORT_MEAN),
                           .short_ninety_ms = mean_up(sum, PLACEGROW_SHORT_NINETY),
                           .longest_wait_ms = mean_up(sum, PLACEGROW_LONGEST_WAIT),
                           .stopped = mean_up(sum, PLACEGROW_STOPPED),
                           .not_ended = mean_up(sum, PLACEGROW_NOT_ENDED),
                           .ended_sum = sum_or_cap(sum, PLACEGROW_ENDED, seeds),
                           .before_sum_ms = sum_or_cap(sum, PLACEGROW_BEFORE, seeds),
                           .after_sum_ms = sum_or_cap(sum, PLACEGROW_AFTER, seeds)};
}

static uint64_t remainder_percent(uint64_t rem, uint64_t base) {
    uint64_t part = 0;
    uint64_t acc = 0;
    for (uint32_t step = 0; step < PERCENT; step++) {
        if (rem >= base - acc) {
            acc = rem - (base - acc);
            part++;
        } else {
            acc += rem;
        }
    }
    return part;
}

int64_t placegrow_percent_of(uint64_t base_ms, uint64_t choice_ms) {
    bool slower = choice_ms > base_ms;
    uint64_t diff = slower ? choice_ms - base_ms : base_ms - choice_ms;
    uint64_t whole;
    if (base_ms == 0) return 0;
    if (diff <= UINT64_MAX / PERCENT) {
        whole = diff * PERCENT / base_ms;
    } else {
        uint64_t quot = diff / base_ms;
        if (quot > (uint64_t)INT64_MAX / PERCENT) return -INT64_MAX;
        whole = quot * PERCENT + remainder_percent(diff % base_ms, base_ms);
    }
    if (whole > (uint64_t)INT64_MAX) whole = (uint64_t)INT64_MAX;
    return slower ? -(int64_t)whole : (int64_t)whole;
}

int64_t placegrow_gain_of(const placegrow_row *row) {
    return placegrow_percent_of(row->before_sum_ms, row->after_sum_ms);
}

static bool brings_twenty(const placegrow_row *today, const placegrow_row *choice) {
    if (choice->ended_sum < today->ended_sum) return false;
    if (placegrow_gain_of(choice) >= PLACEGROW_BIG_PERCENT) return true;
    return choice->ended_sum > today->ended_sum &&
           (choice->ended_sum - today->ended_sum) * PERCENT >= today->ended_sum * PLACEGROW_BIG_PERCENT;
}

placegrow_verdict placegrow_judge_of(const placegrow_row *today, const placegrow_row *choice) {
    placegrow_verdict verdict = {0, 0, true, 0};
    verdict.gain_percent = placegrow_gain_of(&choice[PLACEGROW_RECORDED_LOAD]);
    verdict.more_ended = (int64_t)choice[PLACEGROW_RECORDED_LOAD].ended_sum - (int64_t)today[PLACEGROW_RECORDED_LOAD].ended_sum;
    verdict.brings_nothing = verdict.more_ended < 0 ||
                             (verdict.more_ended == 0 && verdict.gain_percent < PLACEGROW_SMALL_PERCENT);
    for (uint32_t index = 0; index < PLACEGROW_LOADS; index++) {
        if (!brings_twenty(&today[index], &choice[index])) continue;
        verdict.first_twenty_load = load_copies[index];
        break;
    }
    return verdict;
}

static void put_text(core_buf_t *line, const char *text) {
    core_buf_put_str(line, core_str_from_cstr(text));
}

static void put_u64(core_buf_t *line, uint64_t value) {
    core_buf_put_char(line, '\t');
    core_buf_put_u64(line, value);
}

static uint64_t size_of(int64_t value) {
    return value < 0 ? 0u - (uint64_t)value : (uint64_t)value;
}

static void put_i64(core_buf_t *line, int64_t value) {
    put_text(line, value < 0 ? "\t-" : "\t");
    core_buf_put_u64(line, size_of(value));
}

static void put_more_ended(core_buf_t *line, int64_t more_ended) {
    if (more_ended == 0) return;
    put_text(line, ", ");
    core_buf_put_u64(line, size_of(more_ended));
    put_text(line, more_ended < 0 ? " fewer" : " more");
    put_text(line, size_of(more_ended) == 1 ? " job ends" : " jobs end");
}

static bool send_line(core_buf_t *line, const placereplay_out *out) {
    core_buf_put_char(line, '\n');
    return !core_buf_overflow(line) && out->write(out->context, core_buf_cstr(line), core_buf_len(line));
}

static bool write_text_line(placegrow *work, const placereplay_out *out, const char *text) {
    core_buf_t line;
    (void)core_buf_init(&line, work->line, sizeof work->line);
    put_text(&line, text);
    return send_line(&line, out);
}

static bool write_header(placegrow *work, const placereplay_input *base, const placereplay_out *out) {
    core_buf_t line;
    (void)core_buf_init(&line, work->line, sizeof work->line);
    put_text(&line, "Read as a direction, not a forecast in seconds: a day laid over itself is not a busier day.\n");
    put_text(&line, "jobs in the file: ");
    core_buf_put_u64(&line, base->jobs->count);
    put_text(&line, "\nleft out, without run time or processor time: ");
    core_buf_put_u64(&line, work->left_out);
    put_text(&line, "\nseeds: ");
    core_buf_put_u64(&line, base->seeds);
    put_text(&line, "\n\nchoice\tcopies\tmean_ms\tninety_ms\tshort_mean_ms\tshort_ninety_ms\tlongest_wait_ms\tstopped\tnot_ended\tgain_percent");
    return send_line(&line, out);
}

typedef struct placegrow_table {
    core_str_t name;
    const placegrow_row *rows;
} placegrow_table;

static bool write_load_row(placegrow *work, const placereplay_out *out, const placegrow_table *table, uint32_t load) {
    const placegrow_row *row = &table->rows[load];
    core_buf_t line;
    (void)core_buf_init(&line, work->line, sizeof work->line);
    core_buf_put_str(&line, table->name);
    put_u64(&line, load_copies[load]);
    put_u64(&line, row->mean_ms);
    put_u64(&line, row->ninety_ms);
    put_u64(&line, row->short_mean_ms);
    put_u64(&line, row->short_ninety_ms);
    put_u64(&line, row->longest_wait_ms);
    put_u64(&line, row->stopped);
    put_u64(&line, row->not_ended);
    put_i64(&line, placegrow_gain_of(row));
    return send_line(&line, out);
}

static bool write_load_rows(placegrow *work, const placereplay_out *out, const placegrow_table *table) {
    bool sent = true;
    for (uint32_t load = 0; load < PLACEGROW_LOADS && sent; load++) sent = write_load_row(work, out, table, load);
    return sent;
}

static bool write_verdict_row(placegrow *work, const placereplay_out *out, core_str_t name,
                              const placegrow_verdict *verdict) {
    core_buf_t line;
    (void)core_buf_init(&line, work->line, sizeof work->line);
    core_buf_put_str(&line, name);
    if (verdict->brings_nothing) {
        put_text(&line, "\tbrings nothing");
    } else {
        put_i64(&line, verdict->gain_percent);
        core_buf_put_char(&line, '%');
    }
    put_more_ended(&line, verdict->more_ended);
    if (verdict->first_twenty_load == 0) {
        put_text(&line, "\tnone");
    } else {
        put_u64(&line, verdict->first_twenty_load);
    }
    return send_line(&line, out);
}

bool placegrow_write_report(placegrow *work, const placereplay_input *base, const placegrow_choices *choices,
                            const placereplay_out *out) {
    placegrow_table table = {core_str_from_cstr("today"), work->today};
    bool sent = write_header(work, base, out) && write_load_rows(work, out, &table);
    for (uint32_t choice = 0; choice < choices->choice_count && sent; choice++) {
        table = (placegrow_table){choices->names[choice], work->rows[choice]};
        sent = write_load_rows(work, out, &table);
    }
    sent = sent && write_text_line(work, out, "\nchoice\tat_recorded_load\tfirst_20_percent_load");
    for (uint32_t choice = 0; choice < choices->choice_count && sent; choice++) {
        sent = write_verdict_row(work, out, choices->names[choice], &work->verdicts[choice]);
    }
    return sent;
}
