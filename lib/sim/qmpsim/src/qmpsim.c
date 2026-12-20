#include <string.h>

#include "lib/sim/qmpsim/qmpsim.h"

static bool config_valid(const qmpsim_config *config) {
    if (config->steps == NULL && config->step_count > 0u) {
        return false;
    }
    if (config->record_buf == NULL && config->record_cap > 0u) {
        return false;
    }
    return true;
}

bool qmpsim_init(qmpsim *sim, const qmpsim_config *config) {
    if (sim == NULL || config == NULL || !config_valid(config)) {
        return false;
    }
    memset(sim, 0, sizeof *sim);
    sim->config = *config;
    return true;
}

static bool valid_socket_path(core_str_t path) {
    if (path.ptr == NULL || path.len == 0u || path.len > QMP_SOCKET_PATH_MAX) {
        return false;
    }
    for (size_t idx = 0u; idx < path.len; idx++) {
        if (path.ptr[idx] == '\0') {
            return false;
        }
    }
    return true;
}

static qmp_io_rc sim_connect(void *context, core_str_t socket_path) {
    qmpsim *sim = context;
    if (sim == NULL || !valid_socket_path(socket_path)) {
        return QMP_IO_ARG;
    }
    if (sim->open) {
        return QMP_IO_OPEN;
    }
    sim->connect_calls++;
    memcpy(sim->last_path, socket_path.ptr, socket_path.len);
    sim->last_path[socket_path.len] = '\0';
    sim->last_path_len = socket_path.len;
    if (sim->config.connect_result != QMP_IO_OK) {
        return sim->config.connect_result;
    }
    sim->open = true;
    sim->peer_closed = false;
    return QMP_IO_OK;
}

static void record_bytes(qmpsim *sim, const void *buf, size_t take) {
    size_t avail = sim->config.record_cap - sim->record_len;
    if (take > avail) {
        sim->record_overflow = true;
        take = avail;
    }
    if (take > 0u) {
        memcpy(sim->config.record_buf + sim->record_len, buf, take);
        sim->record_len += take;
    }
}

static qmp_io_rc sim_send(void *context, const void *buf, size_t len, size_t *sent) {
    qmpsim *sim = context;
    if (sim == NULL || buf == NULL || sent == NULL || len == 0u) {
        return QMP_IO_ARG;
    }
    if (!sim->open) {
        return QMP_IO_CLOSED;
    }
    if (sim->peer_closed) {
        return QMP_IO_NET;
    }
    sim->send_calls++;
    size_t chunk = sim->config.max_send_chunk;
    size_t take = (chunk > 0u && chunk < len) ? chunk : len;
    record_bytes(sim, buf, take);
    *sent = take;
    return QMP_IO_OK;
}

static qmp_io_rc deliver_line(core_str_t line, char *out_buf, size_t out_cap, size_t *out_len) {
    size_t len = line.len;
    if (line.ptr == NULL && len > 0u) {
        return QMP_IO_ARG;
    }
    if (len > 0u && line.ptr[len - 1u] == '\n') {
        len--;
    }
    if (len > 0u && line.ptr[len - 1u] == '\r') {
        len--;
    }
    if (len > out_cap) {
        return QMP_IO_TOO_LONG;
    }
    if (len > 0u) {
        memcpy(out_buf, line.ptr, len);
    }
    *out_len = len;
    return QMP_IO_OK;
}

static qmp_io_rc run_step(qmpsim *sim, char *out_buf, size_t out_cap, size_t *out_len) {
    const qmpsim_step *step = &sim->config.steps[sim->step_pos++];
    switch (step->kind) {
    case QMPSIM_STEP_LINE:
        return deliver_line(step->line, out_buf, out_cap, out_len);
    case QMPSIM_STEP_AGAIN:
        return QMP_IO_AGAIN;
    case QMPSIM_STEP_CLOSE:
        sim->peer_closed = true;
        return QMP_IO_CLOSED;
    case QMPSIM_STEP_NET_ERR:
        return QMP_IO_NET;
    default:
        return QMP_IO_ARG;
    }
}

static qmp_io_rc sim_recv_line(void *context, char *out_buf, size_t out_cap, size_t *out_len) {
    qmpsim *sim = context;
    if (sim == NULL || out_buf == NULL || out_len == NULL || out_cap == 0u) {
        return QMP_IO_ARG;
    }
    if (!sim->open || sim->peer_closed) {
        return QMP_IO_CLOSED;
    }
    sim->recv_calls++;
    if (sim->step_pos >= sim->config.step_count) {
        return QMP_IO_AGAIN;
    }
    return run_step(sim, out_buf, out_cap, out_len);
}

static qmp_io_rc sim_close(void *context) {
    qmpsim *sim = context;
    if (sim == NULL) {
        return QMP_IO_ARG;
    }
    if (!sim->open) {
        return QMP_IO_CLOSED;
    }
    sim->close_calls++;
    sim->open = false;
    sim->peer_closed = false;
    return QMP_IO_OK;
}

static const qmp_port_ops sim_port_ops = {sim_connect, sim_send, sim_recv_line, sim_close};

qmp_port qmpsim_port(qmpsim *sim) {
    qmp_port port = {&sim_port_ops, sim};
    return port;
}

core_str_t qmpsim_recorded(const qmpsim *sim) {
    if (sim == NULL || sim->config.record_buf == NULL) {
        return (core_str_t){NULL, 0u};
    }
    return (core_str_t){sim->config.record_buf, sim->record_len};
}

bool qmpsim_record_overflow(const qmpsim *sim) {
    return sim != NULL && sim->record_overflow;
}

core_str_t qmpsim_last_path(const qmpsim *sim) {
    if (sim == NULL) {
        return (core_str_t){NULL, 0u};
    }
    return (core_str_t){sim->last_path, sim->last_path_len};
}

bool qmpsim_is_open(const qmpsim *sim) {
    return sim != NULL && sim->open;
}

size_t qmpsim_step_index(const qmpsim *sim) {
    return sim != NULL ? sim->step_pos : 0u;
}

qmp_io_rc qmpsim_connect(qmpsim *sim, core_str_t socket_path) {
    return sim_connect(sim, socket_path);
}

qmp_io_rc qmpsim_send(qmpsim *sim, const void *buf, size_t len, size_t *sent) {
    return sim_send(sim, buf, len, sent);
}

qmp_io_rc qmpsim_recv_line(qmpsim *sim, char *out_buf, size_t out_cap, size_t *out_len) {
    return sim_recv_line(sim, out_buf, out_cap, out_len);
}

qmp_io_rc qmpsim_close(qmpsim *sim) {
    return sim_close(sim);
}
