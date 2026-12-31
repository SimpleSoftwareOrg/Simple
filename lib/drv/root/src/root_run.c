#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/root/src/root_internal.h"
#include "lib/drv/rootkeys/rootkeys.h"
#include "lib/drv/rootpages/rootpages.h"
#include "lib/drv/rootstore/rootstore.h"

static bool application_sound(const ev_application *application, uint16_t front) {
    return application != NULL && application->systems != NULL && front < application->system_count &&
           application->systems[front] != NULL;
}

static bool settings_sound(const root_config *config) {
    if (config->setting_count == 0) return true;
    if (config->settings == NULL || config->setting_count > ROOT_SETTINGS) return false;
    for (uint16_t index = 0; index < config->setting_count; index++) {
        if (config->settings[index].make == NULL || config->settings[index].selector == NULL) return false;
    }
    return true;
}

static bool tables_sound(const root_config *config) {
    if (config->binding_count > 0 && config->bindings == NULL) return false;
    return root_drivers_sound(config->drivers, config->driver_count) && settings_sound(config);
}

static bool config_sound(const root_config *config) {
    if (config == NULL || config->program == NULL || config->program[0] == '\0' || config->host == NULL) return false;
    if (!application_sound(config->host->application, config->front)) return false;
    if (!tables_sound(config)) return false;
    return config->keys_selector != NULL && config->endpoints_selector != NULL;
}

static bool world_sound(const root_world *world) {
    if (world == NULL || world->open == NULL || world->say == NULL || world->stopping == NULL) return false;
    if (world->lock.ops == NULL || world->mono.ops == NULL || world->listener == NULL) return false;
    return world->transport.exchange != NULL;
}

root_crew root_crew_of(const root_job *job) {
    return (root_crew){.world = job->world, .memory = job->memory, .program = job->config->program};
}

static int32_t usage(root_job *job) {
    root_crew crew = root_crew_of(job);
    core_buf_t line;
    if (!core_buf_init(&line, job->memory->line, sizeof job->memory->line)) return ROOT_EXIT_USAGE;
    root_line_put(&line, "usage: ");
    root_line_put(&line, job->config->program);
    root_line_put(&line, " serve --dir D --port P [--origin O]... [--credentials PATH] [--media-port P --media-origin O]");
    root_line_say(&crew, &line, true);
    return ROOT_EXIT_USAGE;
}

int32_t root_load(root_job *job) {
    root_crew crew = root_crew_of(job);
    return root_credentials_load(&crew);
}

int32_t root_access_check(root_job *job) {
    root_crew crew = root_crew_of(job);
    int32_t code;
    job->memory->access.local_allowed = job->config->local_access;
    code = root_access_take(&crew);
    if (code == ROOT_GOING) code = root_store_take(&crew, job->config->key_store);
    if (code != ROOT_GOING) return code;
    if (job->config->key_page != NULL) root_keys_take(&crew, job->config->key_page, job->config->host->application);
    root_pages_take(&crew, job->config->club_page);
    return root_line_take(&crew, job->config->line);
}

static int32_t settings_check(root_job *job) {
    root_crew crew = root_crew_of(job);
    job->memory->settings = job->config->settings;
    job->memory->setting_count = job->config->setting_count;
    return root_settings_check(&crew);
}

static bool application_checks(const root_config *config, char *problem) {
    return config->check == NULL || config->check(config->check_context, problem, ROOT_PROBLEM_BYTES);
}

static bool page_checks(const root_club_page *page, char *problem) {
    if (page == NULL || page->check == NULL) return true;
    return page->check(page->asks.context, problem, ROOT_PROBLEM_BYTES);
}

int32_t root_start_check(root_job *job) {
    root_crew crew = root_crew_of(job);
    char *problem = job->memory->problem;
    memset(problem, 0, ROOT_PROBLEM_BYTES);
    if (application_checks(job->config, problem) && page_checks(job->memory->pages.fitting, problem)) return settings_check(job);
    problem[ROOT_PROBLEM_BYTES - 1u] = '\0';
    return root_fail_on(&crew, "the start check found: ", core_str_from_cstr(problem));
}

static void say_counts(root_job *job) {
    root_crew crew = root_crew_of(job);
    root_memory *memory = job->memory;
    core_buf_t line;
    if (job->config->counts == NULL || !core_buf_init(&line, memory->line, sizeof memory->line)) return;
    memset(memory->problem, 0, ROOT_PROBLEM_BYTES);
    job->config->counts(job->config->check_context, memory->problem, ROOT_PROBLEM_BYTES);
    memory->problem[ROOT_PROBLEM_BYTES - 1u] = '\0';
    root_line_put(&line, memory->problem);
    root_line_say(&crew, &line, false);
}

int32_t root_serve_begin(root_job *job) {
    root_crew crew = root_crew_of(job);
    say_counts(job);
    return root_listen_all(&crew);
}

int32_t root_turn(root_job *job) {
    root_crew crew = root_crew_of(job);
    return root_turn_one(&crew);
}

int32_t root_serve(root_job *job) {
    int32_t code = root_serve_begin(job);
    while (code == ROOT_GOING) code = root_turn(job);
    return code;
}

static int32_t begin(root_job *job, const root_words *words) {
    int32_t code;
    if (!root_args_parse(words, &job->memory->args)) return usage(job);
    code = root_load(job);
    if (code == ROOT_GOING) code = root_access_check(job);
    if (code == ROOT_GOING) code = root_start_check(job);
    return code;
}

int32_t root_begin(root_job *job, const root_words *words) {
    memset(job->memory, 0, sizeof *job->memory);
    if (config_sound(job->config)) return begin(job, words);
    root_said said = {.line = core_str_from_cstr("root: the root configuration is invalid"), .error = true};
    root_say(job->world, &said);
    return ROOT_EXIT_FAILED;
}

int32_t root_begin_next(root_job *job, const root_words *words) {
    memset(job->memory, 0, sizeof *job->memory);
    job->memory->pageline.allow_missing = true;
    if (config_sound(job->config)) return begin(job, words);
    root_said said = {.line = core_str_from_cstr("root: the root configuration is invalid"), .error = true};
    root_say(job->world, &said);
    return ROOT_EXIT_FAILED;
}

int32_t root_run(const root_world *world, root_memory *memory, const root_config *config, const root_words *words) {
    root_job job = {.world = world, .memory = memory, .config = config};
    root_crew crew;
    int32_t code;
    if (memory == NULL || !world_sound(world)) return ROOT_EXIT_FAILED;
    code = root_begin(&job, words);
    if (!config_sound(config)) return code;
    crew = root_crew_of(&job);
    if (code == ROOT_GOING) code = root_start(&job);
    if (code == ROOT_GOING) code = root_serve(&job);
    return root_exit(&crew, code);
}
