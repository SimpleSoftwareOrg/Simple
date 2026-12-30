#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/ds/demand/demand.h"
#include "lib/ds/placerule/tests/placerule_kit.h"

static void expect(ctest_t *test, const placerule_machine *machine, const placerule_job *job, placerule_reason reason) {
    CHECK_EQ_U64(test, placerule_fits(machine, job), reason);
}

static void t_a_job_fits_an_empty_machine(ctest_t *test) {
    placerule_machine machine = kit_machine();
    placerule_job job = placerule_kit_job();
    expect(test, &machine, &job, PLACERULE_FITS);
}

static void t_a_closed_machine_takes_nothing(ctest_t *test) {
    placerule_machine machine = kit_machine();
    placerule_job job = placerule_kit_job();
    machine.open = false;
    expect(test, &machine, &job, PLACERULE_NOT_OPEN);
}

static void t_memory_is_a_hard_limit(ctest_t *test) {
    placerule_machine machine = kit_machine();
    placerule_job job = placerule_kit_job();
    job.claim.memory_kib = 1000;
    expect(test, &machine, &job, PLACERULE_FITS);
    job.claim.memory_kib = 1001;
    expect(test, &machine, &job, PLACERULE_MEMORY);
    job.claim.memory_kib = 100;
    machine.booked.memory_kib = 900;
    expect(test, &machine, &job, PLACERULE_FITS);
    machine.booked.memory_kib = 901;
    expect(test, &machine, &job, PLACERULE_MEMORY);
}

static void t_disk_space_is_a_hard_limit(ctest_t *test) {
    placerule_machine machine = kit_machine();
    placerule_job job = placerule_kit_job();
    job.claim.space_kib = 500;
    expect(test, &machine, &job, PLACERULE_FITS);
    job.claim.space_kib = 501;
    expect(test, &machine, &job, PLACERULE_SPACE);
    job.claim.space_kib = 50;
    machine.booked.space_kib = 451;
    expect(test, &machine, &job, PLACERULE_SPACE);
}

static void t_space_held_by_ended_jobs_counts(ctest_t *test) {
    placerule_machine machine = kit_machine();
    placerule_job job = placerule_kit_job();
    machine.held_space_kib = 451;
    expect(test, &machine, &job, PLACERULE_SPACE);
    machine.held_space_kib = 450;
    expect(test, &machine, &job, PLACERULE_FITS);
    machine.running = 1;
    machine.booked.space_kib = 1;
    expect(test, &machine, &job, PLACERULE_SPACE);
}

static void t_an_empty_machine_takes_a_job_with_too_many_threads(ctest_t *test) {
    placerule_machine machine = kit_machine();
    placerule_job job = placerule_kit_job();
    job.claim.processor_milli = 40000;
    job.claim.disk_operations_per_s = 4000;
    job.claim.network_kib_per_s = 3000;
    expect(test, &machine, &job, PLACERULE_FITS);
    machine.booked.processor_milli = 1;
    expect(test, &machine, &job, PLACERULE_PROCESSOR);
}

static void t_a_booked_processor_refuses(ctest_t *test) {
    placerule_machine machine = kit_machine();
    placerule_job job = placerule_kit_job();
    machine.booked.processor_milli = 10000;
    expect(test, &machine, &job, PLACERULE_FITS);
    machine.booked.processor_milli = 10001;
    expect(test, &machine, &job, PLACERULE_PROCESSOR);
}

static void t_booked_disk_operations_refuse(ctest_t *test) {
    placerule_machine machine = kit_machine();
    placerule_job job = placerule_kit_job();
    machine.booked.disk_operations_per_s = 360;
    expect(test, &machine, &job, PLACERULE_FITS);
    machine.booked.disk_operations_per_s = 361;
    expect(test, &machine, &job, PLACERULE_DISK);
}

static void t_a_booked_network_refuses(ctest_t *test) {
    placerule_machine machine = kit_machine();
    placerule_job job = placerule_kit_job();
    machine.booked.network_kib_per_s = 270;
    expect(test, &machine, &job, PLACERULE_FITS);
    machine.booked.network_kib_per_s = 271;
    expect(test, &machine, &job, PLACERULE_NETWORK);
}

static void t_a_build_leaves_the_room_of_two_bursts(ctest_t *test) {
    placerule_machine machine = kit_machine();
    placerule_job build = placerule_kit_job();
    machine.booked.memory_kib = 300;
    machine.burst_kib[0] = 400;
    machine.burst_kib[1] = 200;
    expect(test, &machine, &build, PLACERULE_FITS);
    build.claim.memory_kib = 101;
    expect(test, &machine, &build, PLACERULE_MEMORY);
}

static void t_a_new_burst_takes_the_place_of_a_smaller_one(ctest_t *test) {
    placerule_machine machine = kit_machine();
    placerule_job session = placerule_kit_job();
    machine.booked.memory_kib = 300;
    machine.burst_kib[0] = 400;
    machine.burst_kib[1] = 100;
    session.burst_kib = 200;
    expect(test, &machine, &session, PLACERULE_FITS);
    session.burst_kib = 201;
    expect(test, &machine, &session, PLACERULE_MEMORY);
    machine.burst_kib[0] = 100;
    machine.burst_kib[1] = 400;
    expect(test, &machine, &session, PLACERULE_MEMORY);
    session.burst_kib = 50;
    expect(test, &machine, &session, PLACERULE_FITS);
}

static void t_the_largest_values_do_not_overflow(ctest_t *test) {
    placerule_machine machine = kit_machine();
    placerule_job job = placerule_kit_job();
    machine.size.memory_kib = DEMAND_LARGEST;
    machine.size.space_kib = DEMAND_LARGEST;
    machine.booked.memory_kib = DEMAND_LARGEST;
    expect(test, &machine, &job, PLACERULE_MEMORY);
    machine.booked.memory_kib = 0;
    job.burst_kib = DEMAND_LARGEST;
    expect(test, &machine, &job, PLACERULE_MEMORY);
    job.burst_kib = 0;
    machine.booked.space_kib = DEMAND_LARGEST;
    expect(test, &machine, &job, PLACERULE_SPACE);
    machine.booked.space_kib = 0;
    machine.size.processor_milli = DEMAND_LARGEST;
    job.claim.processor_milli = DEMAND_LARGEST;
    expect(test, &machine, &job, PLACERULE_FITS);
    machine.booked.processor_milli = DEMAND_LARGEST;
    expect(test, &machine, &job, PLACERULE_PROCESSOR);
}

CTEST_SUITE("placerule_fits",
            {"a_job_fits_an_empty_machine", t_a_job_fits_an_empty_machine},
            {"a_closed_machine_takes_nothing", t_a_closed_machine_takes_nothing},
            {"memory_is_a_hard_limit", t_memory_is_a_hard_limit},
            {"disk_space_is_a_hard_limit", t_disk_space_is_a_hard_limit},
            {"space_held_by_ended_jobs_counts", t_space_held_by_ended_jobs_counts},
            {"an_empty_machine_takes_a_job_with_too_many_threads", t_an_empty_machine_takes_a_job_with_too_many_threads},
            {"a_booked_processor_refuses", t_a_booked_processor_refuses},
            {"booked_disk_operations_refuse", t_booked_disk_operations_refuse},
            {"a_booked_network_refuses", t_a_booked_network_refuses},
            {"a_build_leaves_the_room_of_two_bursts", t_a_build_leaves_the_room_of_two_bursts},
            {"a_new_burst_takes_the_place_of_a_smaller_one", t_a_new_burst_takes_the_place_of_a_smaller_one},
            {"the_largest_values_do_not_overflow", t_the_largest_values_do_not_overflow})
