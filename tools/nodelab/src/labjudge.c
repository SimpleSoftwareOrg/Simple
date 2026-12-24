#include "tools/nodelab/labjudge.h"

#include <inttypes.h>

#include "tools/nodelab/labdigest.h"

typedef bool (*labtaker)(labjudge *judge, const labline *line);

static const core_str_t no_key = {"-", 1};

static void fault(labjudge *judge, core_str_t key, uint64_t job, const char *words) {
    judge->faults++;
    (void)fprintf(judge->log, "%.*s %" PRIu64 " %s\n", (int32_t)key.len, key.ptr, job, words);
}

static labjob *find_job(labjudge *judge, uint64_t number) {
    for (uint32_t index = 0; index < judge->job_count; index++) {
        if (judge->jobs[index].number == number) return &judge->jobs[index];
    }
    return NULL;
}

static labtry *find_try(labjudge *judge, const labline *line) {
    for (uint32_t index = 0; index < judge->try_count; index++) {
        labtry *found = &judge->tries[index];
        if (found->number != line->placed) continue;
        if (found->job->number != line->part[LAB_JOB] || (found->key.len > 0 && !core_str_eq(found->key, line->key))) return NULL;
        found->key = line->key;
        return found;
    }
    return NULL;
}

static bool take_wanted(labjudge *judge, const labline *line) {
    if (judge->job_count == LAB_JOBS) return false;
    judge->jobs[judge->job_count++] = (labjob){.number = line->part[LAB_RECORD], .exclusive = line->part[LAB_CLASS] == LAB_EXCLUSIVE};
    return true;
}

static bool take_placed(labjudge *judge, const labline *line) {
    labjob *job = find_job(judge, line->part[LAB_JOB]);
    if (job == NULL || judge->try_count == LAB_TRIES) return false;
    judge->tries[judge->try_count++] = (labtry){.job = job, .number = line->part[LAB_RECORD], .node = line->part[LAB_NODE]};
    return true;
}

static void close_try(labjudge *judge, const labtry *closed, bool result) {
    bool again = closed->ended || closed->not_started;
    if (again) fault(judge, closed->key, closed->job->number, "rule 3: a second end of one try");
    closed->job->failures += again || result ? 0 : 1;
}

static const char *fault_of_end(const labjob *job, bool result, bool counts) {
    if (!result) return counts ? "rule 3: an end without a result counts" : NULL;
    if (counts) return job->results > 0 ? "rule 3: a second result" : NULL;
    return job->exclusive ? "rule 3: an extra end of an exclusive job" : NULL;
}

static void count_end(labjudge *judge, const labtry *ended, bool result, bool counts) {
    const char *words = fault_of_end(ended->job, result, counts);
    if (words != NULL) fault(judge, ended->key, ended->job->number, words);
    ended->job->results += result && counts ? 1 : 0;
}

static bool take_ended(labjudge *judge, const labline *line) {
    bool result = line->part[LAB_CAUSE] <= LAB_DISK;
    bool counts = line->part[LAB_MARK] == LAB_COUNTS;
    labtry *ended = find_try(judge, line);
    if (ended == NULL) return false;
    close_try(judge, ended, result && counts);
    ended->ended = true;
    ended->cause = line->part[LAB_CAUSE];
    ended->code = line->part[LAB_CODE];
    ended->digest = line->digest;
    count_end(judge, ended, result, counts);
    return true;
}

static bool take_not_started(labjudge *judge, const labline *line) {
    labtry *closed = find_try(judge, line);
    if (closed == NULL) return false;
    close_try(judge, closed, false);
    closed->not_started = true;
    return true;
}

static bool take_dropped(labjudge *judge, const labline *line) {
    labjob *job = find_job(judge, line->part[LAB_JOB]);
    if (job == NULL) return false;
    if (job->failures < LAB_DROP_TRIES) fault(judge, no_key, job->number, "rule 3: dropped before 8 tries");
    job->dropped = true;
    return true;
}

static bool take_health(labjudge *judge, const labline *line) {
    (void)judge;
    (void)line;
    return true;
}

static bool take_start(labjudge *judge, const labline *line) {
    labtry *started = find_try(judge, line);
    if (started == NULL || started->node != line->part[LAB_NODE]) {
        fault(judge, line->key, line->part[LAB_JOB], "rule 1: a start that the head did not place there");
        return true;
    }
    if (started->starts > 0) fault(judge, line->key, started->job->number, "rule 1: a second start");
    if (started->not_started) fault(judge, line->key, started->job->number, "rule 1: a start of a try closed as not started");
    started->starts++;
    started->start_ms = line->part[LAB_AT];
    return true;
}

static bool take_finish(labjudge *judge, const labline *line) {
    labtry *finished = find_try(judge, line);
    if (finished == NULL || finished->finishes >= finished->starts) {
        fault(judge, line->key, line->part[LAB_JOB], "rule 1: an end without a start of its own");
    }
    if (finished == NULL) return true;
    finished->finishes++;
    finished->finish_ms = line->part[LAB_AT];
    finished->finish_code = line->part[LAB_CODE];
    return true;
}

static bool take_twice(labjudge *judge, const labline *line) {
    fault(judge, line->key, line->part[LAB_JOB], "rule 2: two copies at the same time");
    return true;
}

static bool take_killed(labjudge *judge, const labline *line) {
    if (judge->kill_count == LAB_KILLS || line->part[LAB_FROM] > line->part[LAB_TO]) return false;
    judge->kills[judge->kill_count++] = (labkill){line->part[LAB_NODE], line->part[LAB_FROM], line->part[LAB_TO]};
    return true;
}

static bool take_mortal(labjudge *judge, const labline *line) {
    labjob *job = find_job(judge, line->part[LAB_JOB]);
    if (job == NULL) return false;
    job->mortal = true;
    return true;
}

static const labtaker takers[LAB_KINDS] = {
    [LAB_START] = take_start, [LAB_FINISH] = take_finish, [LAB_TWICE] = take_twice, [LAB_KILLED] = take_killed,
    [LAB_MORTAL] = take_mortal, [LAB_WANTED] = take_wanted, [LAB_PLACED] = take_placed, [LAB_ENDED] = take_ended,
    [LAB_NOT_STARTED] = take_not_started, [LAB_DROPPED] = take_dropped, [LAB_HEALTH] = take_health,
};

static bool in_order(labjudge *judge, const labline *line) {
    if (line->kind < LAB_WANTED) return true;
    if (line->part[LAB_RECORD] <= judge->record) return false;
    judge->record = line->part[LAB_RECORD];
    return true;
}

static bool read_text(labjudge *judge, core_str_t text, labkind first, labkind last) {
    const char *name = first == LAB_START ? "witness" : "list";
    uint32_t number = 0;
    labline line;
    if (text.len == 0) (void)fprintf(judge->log, "the %s is empty\n", name);
    while (text.len > 0) {
        number++;
        if (!labline_next(&text, first, last, &line) || !in_order(judge, &line) || !takers[line.kind](judge, &line)) {
            (void)fprintf(judge->log, "line %u of the %s cannot be read\n", number, name);
            return false;
        }
    }
    return number > 0;
}

static bool is_excused(const labjudge *judge, const labtry *lost) {
    if (lost->job->mortal) return true;
    for (uint32_t index = 0; index < judge->kill_count; index++) {
        const labkill *kill = &judge->kills[index];
        bool over = lost->starts > 0 && kill->to_ms < lost->start_ms;
        bool late = lost->finishes > 0 && kill->from_ms > lost->finish_ms + LAB_LATE_MS;
        if (kill->node == lost->node && !over && !late) return true;
    }
    return false;
}

static bool has_digest_of_output(const labtry *ended) {
    char text[LAB_OUTPUT_BYTES];
    char digits[LAB_DIGEST_BYTES];
    core_buf_t output;
    core_buf_t digest;
    (void)core_buf_init(&output, text, sizeof text);
    (void)core_buf_init(&digest, digits, sizeof digits);
    return labdigest_output(ended->job->number, ended->key, &output) && labdigest_of(core_buf_str(&output), &digest)
        && core_str_eq(ended->digest, core_buf_str(&digest));
}

static void check_exit(labjudge *judge, const labtry *ended) {
    uint64_t job = ended->job->number;
    bool noted = ended->finishes > 0;
    if (!noted && (!ended->job->mortal || ended->code <= LAB_SIGNAL_CODE)) fault(judge, ended->key, job, "rule 4: an exit that the program did not note");
    if (noted && ended->code != ended->finish_code) fault(judge, ended->key, job, "rule 4: another code than the program had");
    if (noted && !has_digest_of_output(ended)) fault(judge, ended->key, job, "rule 4: another digest than that of the output");
}

static void check_try(labjudge *judge, const labtry *closed) {
    bool gone = closed->ended && closed->cause >= LAB_REBOOT;
    if (closed->ended && closed->cause == LAB_EXIT) {
        check_exit(judge, closed);
    } else if (gone && !is_excused(judge, closed)) {
        fault(judge, closed->key, closed->job->number, "rule 5: lost, and nobody killed its machine then");
    } else if (!gone && closed->finishes > 0) {
        fault(judge, closed->key, closed->job->number, "rule 5: an end that is not stored as an exit");
    }
}

static void check_job(labjudge *judge, const labjob *job) {
    if (job->results == 0 && !job->dropped) fault(judge, no_key, job->number, "rule 3: no result");
    if (job->results > 0 && job->dropped) fault(judge, no_key, job->number, "rule 3: dropped, but it has a result");
}

labverdict labjudge_texts(labjudge *judge, core_str_t witness, core_str_t list) {
    judge->faults = judge->job_count = judge->try_count = judge->kill_count = 0;
    judge->record = 0;
    if (!read_text(judge, list, LAB_WANTED, LAB_HEALTH) || !read_text(judge, witness, LAB_START, LAB_MORTAL)) return LAB_UNREADABLE;
    if (judge->job_count == 0) {
        (void)fprintf(judge->log, "the list has no job\n");
        return LAB_UNREADABLE;
    }
    for (uint32_t index = 0; index < judge->job_count; index++) check_job(judge, &judge->jobs[index]);
    for (uint32_t index = 0; index < judge->try_count; index++) check_try(judge, &judge->tries[index]);
    return judge->faults == 0 ? LAB_GOOD : LAB_BROKEN;
}
