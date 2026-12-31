/* Kept by hand (generator removed on 31 December 2026, last in 63113b7d2). */
#include "lib/ds/rulesteps/tests/rulesteps_gate.h"

const rulesteps_gate_flag rulesteps_gate_flags[RULESTEPS_GATE_FLAGS] = {
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-O2"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-std=c17"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-Wall"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-Wextra"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-Wpedantic"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-Werror"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-Wconversion"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-Wsign-conversion"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-Wshadow"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-Wcast-qual"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-Wvla"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-Wframe-larger-than=512"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-Wformat=2"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-Wnull-dereference"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-Wimplicit-fallthrough"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-D__builtin_alloca(...)="
     "__builtin_alloca(c_rigor_gate_bans___builtin_alloca)"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-D__builtin_alloca_uninitialized(...)="
     "__builtin_alloca_uninitialized(c_rigor_gate_bans___builtin_alloca_uninitialized)"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-D__builtin_alloca_with_align(...)="
     "__builtin_alloca_with_align(c_rigor_gate_bans___builtin_alloca_with_align)"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-D__builtin_alloca_with_align_uninitialized(...)="
     "__builtin_alloca_with_align_uninitialized(c_rigor_gate_bans___builtin_alloca_with_align_uninitialized)"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-D__builtin_frame_address(...)="
     "__builtin_frame_address(c_rigor_gate_bans___builtin_frame_address)"},
    {BUILDGRAPH_RELEASE, RULESTEPS_COMPILE, "-D__builtin_return_address(...)="
     "__builtin_return_address(c_rigor_gate_bans___builtin_return_address)"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-O1"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-g"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-fsanitize=address,undefined,leak"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-fno-sanitize-recover=all"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-fno-omit-frame-pointer"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-std=c17"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-Wall"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-Wextra"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-Wpedantic"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-Werror"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-Wconversion"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-Wsign-conversion"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-Wshadow"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-Wcast-qual"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-Wvla"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-Wframe-larger-than=512"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-Wformat=2"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-Wnull-dereference"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-Wimplicit-fallthrough"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-D__builtin_alloca(...)="
     "__builtin_alloca(c_rigor_gate_bans___builtin_alloca)"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-D__builtin_alloca_uninitialized(...)="
     "__builtin_alloca_uninitialized(c_rigor_gate_bans___builtin_alloca_uninitialized)"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-D__builtin_alloca_with_align(...)="
     "__builtin_alloca_with_align(c_rigor_gate_bans___builtin_alloca_with_align)"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-D__builtin_alloca_with_align_uninitialized(...)="
     "__builtin_alloca_with_align_uninitialized(c_rigor_gate_bans___builtin_alloca_with_align_uninitialized)"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-D__builtin_frame_address(...)="
     "__builtin_frame_address(c_rigor_gate_bans___builtin_frame_address)"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_COMPILE, "-D__builtin_return_address(...)="
     "__builtin_return_address(c_rigor_gate_bans___builtin_return_address)"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_LINK, "-fsanitize=address,undefined,leak"},
    {BUILDGRAPH_SANITIZER, RULESTEPS_LINK, "-static-libgcc"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-O1"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-g"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-fsanitize=fuzzer,address,undefined"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-fno-sanitize-recover=all"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-fno-omit-frame-pointer"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-std=c17"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-Wall"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-Wextra"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-Wpedantic"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-Werror"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-Wconversion"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-Wsign-conversion"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-Wshadow"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-Wcast-qual"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-Wvla"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-Wframe-larger-than=512"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-Wformat=2"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-Wnull-dereference"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-Wimplicit-fallthrough"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-D__builtin_alloca(...)="
     "__builtin_alloca(c_rigor_gate_bans___builtin_alloca)"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-D__builtin_alloca_uninitialized(...)="
     "__builtin_alloca_uninitialized(c_rigor_gate_bans___builtin_alloca_uninitialized)"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-D__builtin_alloca_with_align(...)="
     "__builtin_alloca_with_align(c_rigor_gate_bans___builtin_alloca_with_align)"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-D__builtin_alloca_with_align_uninitialized(...)="
     "__builtin_alloca_with_align_uninitialized(c_rigor_gate_bans___builtin_alloca_with_align_uninitialized)"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-D__builtin_frame_address(...)="
     "__builtin_frame_address(c_rigor_gate_bans___builtin_frame_address)"},
    {BUILDGRAPH_FUZZ, RULESTEPS_COMPILE, "-D__builtin_return_address(...)="
     "__builtin_return_address(c_rigor_gate_bans___builtin_return_address)"},
    {BUILDGRAPH_FUZZ, RULESTEPS_LINK, "-fsanitize=fuzzer,address,undefined"},
    {BUILDGRAPH_FUZZ, RULESTEPS_LINK, "-static-libgcc"},
    {BUILDGRAPH_FUZZ, RULESTEPS_LINK, "-nostdlib++"},
};
