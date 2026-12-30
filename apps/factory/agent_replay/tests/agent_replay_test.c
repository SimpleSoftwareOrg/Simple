#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/factory/agent_replay/agy.h"
#include "apps/factory/agent_replay/agy_limit.h"
#include "apps/factory/agent_replay/auth.h"
#include "apps/factory/agent_replay/crashed.h"
#include "apps/factory/agent_replay/failed.h"
#include "apps/factory/agent_replay/limit.h"
#include "apps/factory/agent_replay/quota.h"
#include "apps/factory/agent_replay/rate_limit.h"
#include "apps/factory/agent_replay/recorded.h"
#include "apps/factory/agent_replay/timeout.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/run_agent/tests/agent_bench.h"

enum { RUN = 1000, STEPS = 7, TOOLS = 7, USAGES = 6, SPLITS = 3, LINES = 21, RECORDED_BYTES = 42713, KILLED = 137 };

static const uint32_t step_starts[STEPS] = {0u, 14437u, 18751u, 25799u, 36184u, 38531u, 40322u};
static const uint32_t tool_starts[TOOLS] = {304u, 7512u, 14741u, 19055u, 26103u, 36488u, 38835u};
static const uint32_t tool_steps[TOOLS] = {1u, 1u, 2u, 3u, 4u, 5u, 6u};
static const char *const tool_names[TOOLS] = {"write", "write", "shell", "shell", "shell", "shell", "shell"};
static const uint64_t usage_tokens[USAGES][RUN_AGENT_TOKEN_KINDS] = {
    {4445u, 2073u, 105u, 4864u, 0u}, {2324u, 125u, 19u, 9216u, 0u},   {514u, 89u, 203u, 11520u, 0u},
    {1132u, 71u, 114u, 12032u, 0u},  {1339u, 142u, 1350u, 13056u, 0u}, {1607u, 74u, 264u, 14336u, 0u},
};
static const uint64_t token_totals[RUN_AGENT_TOKEN_KINDS] = {11361u, 2574u, 2055u, 65024u, 0u};
static const uint64_t agy_totals[RUN_AGENT_TOKEN_KINDS] = {600u, 90u, 40u, 70u, 0u};
static const uint64_t agy_usages[3] = {100u, 200u, 300u};
static agent_scan agy_replay_scan;

static run_agent_ended ended_of(uint64_t run_id) {
    run_agent_ended ended;
    memset(&ended, 0, sizeof ended);
    (void)agent_bench_find(RUN_AGENT_ENDED, run_id, &ended, sizeof ended);
    return ended;
}

static bool ended_is(uint64_t run_id, uint8_t outcome, uint8_t cause) {
    run_agent_ended ended = ended_of(run_id);
    return ended.run_id == run_id && ended.outcome == outcome && ended.cause == cause;
}

static bool replay(uint32_t size) {
    uint32_t total = (uint32_t)agent_replay_recorded_len;
    uint32_t chunk = 0;
    if (!agent_bench_open() || agent_bench_want(RUN) != EVTEST_OK) return false;
    for (uint32_t start = 0; start < total; start += size) {
        uint32_t len = total - start < size ? total - start : size;
        if (agent_bench_chunk(RUN, chunk, (const char *)agent_replay_recorded + start, len) != EVTEST_OK) return false;
        chunk++;
    }
    return agent_bench_exit(RUN, 0, PROC_TERM_EXITED, chunk) == EVTEST_OK;
}

static bool steps_hold(uint32_t size) {
    for (uint32_t index = 0; index < STEPS; index++) {
        run_agent_step step;
        if (!agent_bench_output(RUN_AGENT_STEP, index, &step, sizeof step)) return false;
        if (step.step != index + 1u || step.chunk * size + step.offset != step_starts[index]) return false;
    }
    return agent_bench_kinds(RUN_AGENT_STEP) == STEPS;
}

static bool tools_hold(uint32_t size) {
    for (uint32_t index = 0; index < TOOLS; index++) {
        run_agent_tool tool;
        if (!agent_bench_output(RUN_AGENT_TOOL, index, &tool, sizeof tool)) return false;
        if (tool.step != tool_steps[index] || tool.chunk * size + tool.offset != tool_starts[index]) return false;
        if (tool.state != AGENT_TOOL_COMPLETED || strcmp(tool.name, tool_names[index]) != 0) return false;
    }
    return agent_bench_kinds(RUN_AGENT_TOOL) == TOOLS;
}

static bool usages_hold(void) {
    for (uint32_t index = 0; index < USAGES; index++) {
        run_agent_usage usage;
        if (!agent_bench_output(RUN_AGENT_USAGE, index, &usage, sizeof usage)) return false;
        if (usage.step != index + 1u || usage.has_cost != 1u || usage.cost_micro != 0u) return false;
        if (memcmp(usage.tokens, usage_tokens[index], sizeof usage.tokens) != 0) return false;
    }
    return agent_bench_kinds(RUN_AGENT_USAGE) == USAGES;
}

static bool counts_hold(const run_agent_tally *tally) {
    if (tally->lines != LINES || tally->steps != STEPS || tally->tools != TOOLS || tally->usages != USAGES) return false;
    return tally->texts == 1u && tally->malformed == 0u && tally->unknown == 0u;
}

static bool ended_holds(uint32_t chunks) {
    run_agent_ended ended = ended_of(RUN);
    if (ended.outcome != RUN_AGENT_SUCCESS || ended.cause != RUN_AGENT_CAUSE_NONE) return false;
    if (memcmp(ended.tally.tokens, token_totals, sizeof token_totals) != 0 || !counts_hold(&ended.tally)) return false;
    return ended.tally.chunks == chunks && ended.tally.missing == 0u && ended.tally.unlisted == 0u;
}

static bool holds_text(const char *needle) {
    size_t len = strlen(needle);
    for (size_t start = 0; start + len <= agent_replay_recorded_len; start++) {
        if (memcmp(agent_replay_recorded + start, needle, len) == 0) return true;
    }
    return false;
}

static bool fixture_runs(uint64_t run_id, const unsigned char *bytes, size_t len, int32_t code) {
    if (agent_bench_want(run_id) != EVTEST_OK) return false;
    if (agent_bench_chunk(run_id, 0u, (const char *)bytes, (uint32_t)len) != EVTEST_OK) return false;
    return agent_bench_exit(run_id, code, PROC_TERM_EXITED, 1u) == EVTEST_OK;
}

static void t_the_recording_replays_the_same_at_any_split(ctest_t *test) {
    static const uint32_t sizes[SPLITS] = {65536u, 4096u, 1000u};
    static const uint32_t chunks[SPLITS] = {1u, 11u, 43u};
    CHECK_EQ_U64(test, agent_replay_recorded_len, RECORDED_BYTES);
    for (uint32_t index = 0; index < SPLITS; index++) {
        CHECK(test, replay(sizes[index]));
        CHECK(test, steps_hold(sizes[index]));
        CHECK(test, tools_hold(sizes[index]));
        CHECK(test, usages_hold());
        CHECK(test, ended_holds(chunks[index]));
    }
}

static void t_the_recording_holds_no_secret_or_host_path(ctest_t *test) {
    static const char *const needles[] = {"sk-", "Bearer ", "apiKey", "api_key", "/home/", "/data/", "/root/", "localhost",
                                          "/tmp/"};
    for (size_t index = 0; index < sizeof needles / sizeof needles[0]; index++) {
        CHECK(test, !holds_text(needles[index]));
    }
}

static void t_each_class_has_its_fixture(ctest_t *test) {
    CHECK(test, agent_bench_open());
    CHECK(test, fixture_runs(RUN, agent_replay_failed, agent_replay_failed_len, 1));
    CHECK(test, fixture_runs(RUN + 1u, agent_replay_quota, agent_replay_quota_len, 1));
    CHECK(test, fixture_runs(RUN + 2u, agent_replay_auth, agent_replay_auth_len, 1));
    CHECK(test, fixture_runs(RUN + 5u, agent_replay_limit, agent_replay_limit_len, 1));
    CHECK(test, ended_is(RUN, RUN_AGENT_FAILED, RUN_AGENT_CAUSE_ERROR));
    CHECK(test, ended_is(RUN + 1u, RUN_AGENT_QUOTA, RUN_AGENT_CAUSE_QUOTA));
    CHECK(test, ended_is(RUN + 2u, RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_AUTH));
    CHECK(test, ended_is(RUN + 5u, RUN_AGENT_QUOTA, RUN_AGENT_CAUSE_QUOTA));
}

static void t_a_cut_line_and_the_recording_have_their_class(ctest_t *test) {
    CHECK(test, agent_bench_open());
    CHECK(test, fixture_runs(RUN + 3u, agent_replay_crashed, agent_replay_crashed_len, KILLED));
    CHECK(test, fixture_runs(RUN + 4u, agent_replay_recorded, agent_replay_recorded_len, 0));
    CHECK(test, ended_is(RUN + 3u, RUN_AGENT_CRASHED, RUN_AGENT_CAUSE_EXIT));
    CHECK(test, ended_is(RUN + 4u, RUN_AGENT_SUCCESS, RUN_AGENT_CAUSE_NONE));
    CHECK_EQ_U64(test, ended_of(RUN + 3u).tally.malformed, 1u);
}

static void t_a_timeout_fixture_times_out(ctest_t *test) {
    run_agent_ended ended;
    CHECK(test, agent_bench_open());
    CHECK_EQ_I64(test, agent_bench_want(RUN), EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_chunk(RUN, 0u, (const char *)agent_replay_timeout, (uint32_t)agent_replay_timeout_len),
                 EVTEST_OK);
    CHECK_EQ_I64(test, agent_bench_end(RUN_PROC_TIMED_OUT, RUN, 0u), EVTEST_OK);
    ended = ended_of(RUN);
    CHECK_EQ_U64(test, ended.outcome, RUN_AGENT_TIMEOUT);
    CHECK_EQ_U64(test, ended.cause, RUN_AGENT_CAUSE_WALL);
    CHECK_EQ_U64(test, ended.tally.tools, 1u);
    CHECK_EQ_U64(test, ended.tally.steps, 1u);
}

static bool agy_replay_once(uint32_t size) {
    uint32_t total = (uint32_t)agent_replay_agy_len;
    uint32_t chunk = 0;
    if (!agent_bench_open() || agent_bench_want(RUN) != EVTEST_OK) return false;
    for (uint32_t start = 0; start < total; start += size) {
        uint32_t len = total - start < size ? total - start : size;
        if (agent_bench_chunk(RUN, chunk, (const char *)agent_replay_agy + start, len) != EVTEST_OK) return false;
        chunk++;
    }
    return agent_bench_exit(RUN, 0, PROC_TERM_EXITED, chunk) == EVTEST_OK;
}

static bool agy_extras_hold(const run_agent_tally *tally) {
    if (tally->unknown != 1u || tally->malformed != 0u || tally->errors != 0u) return false;
    if (tally->has_cost != 0u || tally->cost_micro != 0u) return false;
    return memcmp(tally->tokens, agy_totals, sizeof agy_totals) == 0;
}

static bool agy_counts_hold(const run_agent_tally *tally) {
    if (tally->lines != 14u || tally->steps != 3u || tally->tools != 2u || tally->tool_errors != 1u) return false;
    if (tally->usages != 3u || tally->texts != 3u) return false;
    return agy_extras_hold(tally);
}

static bool agy_events_hold(void) {
    for (uint32_t index = 0; index < 3u; index++) {
        run_agent_step step;
        run_agent_usage usage;
        if (!agent_bench_output(RUN_AGENT_STEP, index, &step, sizeof step)) return false;
        if (!agent_bench_output(RUN_AGENT_USAGE, index, &usage, sizeof usage)) return false;
        if (step.step != index + 1u || usage.step != index + 1u || usage.has_cost != 0u) return false;
        if (usage.tokens[AGENT_TOKEN_INPUT] != agy_usages[index]) return false;
    }
    return agent_bench_kinds(RUN_AGENT_STEP) == 3u && agent_bench_kinds(RUN_AGENT_USAGE) == 3u;
}

static bool agy_split_holds(uint32_t size) {
    run_agent_ended ended;
    if (!agy_replay_once(size) || !ended_is(RUN, RUN_AGENT_SUCCESS, RUN_AGENT_CAUSE_NONE)) return false;
    ended = ended_of(RUN);
    return agy_counts_hold(&ended.tally) && agy_events_hold();
}

static bool agy_bytes_hold(void) {
    run_agent_tally tally;
    run_agent_end end;
    agent_line line;
    memset(&tally, 0, sizeof tally);
    memset(&end, 0, sizeof end);
    end.kind = RUN_PROC_EXITED;
    end.term_kind = PROC_TERM_EXITED;
    agent_begin(&agy_replay_scan);
    for (size_t index = 0; index < agent_replay_agy_len; index++) {
        agent_input input = {.bytes = agent_replay_agy + index, .len = 1u, .chunk = 0u, .offset = (uint32_t)index};
        if (agent_feed(&agy_replay_scan, &input, &line) != 1u) return false;
        if (line.kind != AGENT_LINE_NONE) run_agent_count(&tally, &line);
    }
    if (agent_finish(&agy_replay_scan, &line)) run_agent_count(&tally, &line);
    return agy_counts_hold(&tally) && run_agent_outcome(run_agent_cause(&end, &tally)) == RUN_AGENT_SUCCESS;
}

static void t_the_agy_fixture_replays_whole_and_by_byte(ctest_t *test) {
    CHECK(test, agy_split_holds(4096u));
    CHECK(test, agy_split_holds(64u));
    CHECK(test, agy_bytes_hold());
}

static void t_the_agy_limit_fixture_hits_quota(ctest_t *test) {
    run_agent_ended ended;
    CHECK(test, agent_bench_open());
    CHECK(test, fixture_runs(RUN, agent_replay_agy_limit, agent_replay_agy_limit_len, 1));
    ended = ended_of(RUN);
    CHECK_EQ_U64(test, ended.outcome, RUN_AGENT_QUOTA);
    CHECK_EQ_U64(test, ended.cause, RUN_AGENT_CAUSE_QUOTA);
    CHECK_EQ_U64(test, ended.tally.first_error, AGENT_ERROR_QUOTA);
}

static void t_a_plain_429_is_the_reached_limit(ctest_t *test) {
    run_agent_ended ended;
    CHECK(test, agent_bench_open());
    CHECK(test, fixture_runs(RUN, agent_replay_rate_limit, agent_replay_rate_limit_len, 1));
    ended = ended_of(RUN);
    CHECK_EQ_U64(test, ended.outcome, RUN_AGENT_QUOTA);
    CHECK_EQ_U64(test, ended.cause, RUN_AGENT_CAUSE_QUOTA);
    CHECK_EQ_U64(test, ended.tally.first_error, AGENT_ERROR_QUOTA);
}

CTEST_SUITE("agent_replay",
            {"the_recording_replays_the_same_at_any_split", t_the_recording_replays_the_same_at_any_split},
            {"the_recording_holds_no_secret_or_host_path", t_the_recording_holds_no_secret_or_host_path},
            {"each_class_has_its_fixture", t_each_class_has_its_fixture},
            {"a_cut_line_and_the_recording_have_their_class", t_a_cut_line_and_the_recording_have_their_class},
            {"a_timeout_fixture_times_out", t_a_timeout_fixture_times_out},
            {"the_agy_fixture_replays_whole_and_by_byte", t_the_agy_fixture_replays_whole_and_by_byte},
            {"the_agy_limit_fixture_hits_quota", t_the_agy_limit_fixture_hits_quota},
            {"a_plain_429_is_the_reached_limit", t_a_plain_429_is_the_reached_limit})
