#include "tools/startcopy/boxgate.h"

#include <asm/unistd.h>
#include <errno.h>
#include <linux/audit.h>
#include <linux/seccomp.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <sys/prctl.h>
#include <unistd.h>

enum {
    BOXGATE_ARCH_OFFSET = 4,
    BOXGATE_NUMBER_OFFSET = 0,
    BOXGATE_X32_BIT = 0x40000000,
    BOXGATE_KEY_RANGE = 3,
    BOXGATE_EXIT_ERROR = 125,
    BOXGATE_EXIT_NO_EXEC = 126,
    BOXGATE_EXIT_NOT_FOUND = 127,
};

const struct sock_filter boxgate_filter[BOXGATE_FILTER_LEN] = {
    BPF_STMT(BPF_LD | BPF_W | BPF_ABS, BOXGATE_ARCH_OFFSET),
    BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, AUDIT_ARCH_X86_64, 1, 0),
    BPF_STMT(BPF_RET, SECCOMP_RET_ERRNO | EPERM),
    BPF_STMT(BPF_LD | BPF_W | BPF_ABS, BOXGATE_NUMBER_OFFSET),
    BPF_JUMP(BPF_JMP | BPF_JGE | BPF_K, BOXGATE_X32_BIT, 0, 1),
    BPF_STMT(BPF_RET, SECCOMP_RET_ERRNO | EPERM),
    BPF_JUMP(BPF_JMP | BPF_JGE | BPF_K, __NR_add_key, 0, 2),
    BPF_JUMP(BPF_JMP | BPF_JGE | BPF_K, __NR_add_key + BOXGATE_KEY_RANGE, 1, 0),
    BPF_STMT(BPF_RET, SECCOMP_RET_ERRNO | EPERM),
    BPF_STMT(BPF_RET, SECCOMP_RET_ALLOW),
};

static int32_t refused(const char *message) {
    fprintf(stderr, "boxgate: %s\n", message);
    return BOXGATE_EXIT_ERROR;
}

int32_t boxgate_run(int32_t count, char *words[]) {
    struct sock_filter filters[BOXGATE_FILTER_LEN];
    struct sock_fprog program;
    if (count < 2) return refused("no words to run");
    memcpy(filters, boxgate_filter, sizeof filters);
    program.len = (unsigned short)BOXGATE_FILTER_LEN;
    program.filter = filters;
    if (prctl(PR_SET_NO_NEW_PRIVS, 1UL, 0UL, 0UL, 0UL) != 0) return refused("no-new-privileges was refused");
    if (prctl(PR_SET_SECCOMP, SECCOMP_MODE_FILTER, &program) != 0) return refused("the filter was refused");
    execvp(words[1], &words[1]);
    bool missing = errno == ENOENT;
    fprintf(stderr, "boxgate: cannot run %s\n", words[1]);
    return missing ? BOXGATE_EXIT_NOT_FOUND : BOXGATE_EXIT_NO_EXEC;
}
