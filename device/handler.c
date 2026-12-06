#include "device/handler.h"
#include "common/message.h"
#include "common/params.h"
#include "common/protocol.h"
#include "device/runtime.h"
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#define PASSWORD_MAX (PASSWORD_LEN - 1)

/* Them "|..." vao r (vi tri pos), bo qua neu het cho */
static void addf(char *r, size_t n, size_t *pos, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int w = vsnprintf(r + *pos, n - *pos, fmt, ap);
    va_end(ap);
    if (w > 0 && (size_t)w < n - *pos) *pos += (size_t)w;
}

static void reply_err(char *r, size_t n, const char *code) {
    snprintf(r, n, "%s|%s", CMD_ERR, code);
}

static void reply_ok(char *r, size_t n, const char *payload) {
    if (payload) snprintf(r, n, "%s|%s", CMD_OK, payload);
    else         snprintf(r, n, "%s", CMD_OK);
}

static const char *state_str(device_state_t s) {
    return s == STATE_ON ? ON_STR : OFF_STR;
}

/* Lenh dieu khien phai co dung app_id + token. 0: hop le, -1: da tra loi loi. */
static int check_auth(device_rt_t *rt, const message_t *m, char *r, size_t n) {
    if (m->argc < 2) { reply_err(r, n, ERR_BAD_ARGS); return -1; }
    if (!auth_check(&rt->auth, m->args[0], m->args[1])) {
        reply_err(r, n, ERR_AUTH_REQUIRED);
        return -1;
    }
    return 0;
}

static int check_argc(const message_t *m, int want, char *r, size_t n) {
    if (m->argc != want) { reply_err(r, n, ERR_BAD_ARGS); return -1; }
    return 0;
}

/* ---- CONNECT|app_id|password ---- */
static void cmd_connect(device_rt_t *rt, const message_t *m, char *r, size_t n) {
    if (check_argc(m, 2, r, n) < 0) return;
    if (strcmp(m->args[1], rt->dev.base.password) != 0) {
        reply_err(r, n, ERR_AUTH_FAILED);
        return;
    }
    char token[TOKEN_LEN];
    if (auth_issue(&rt->auth, m->args[0], token) < 0) {
        if (m->args[0][0] == '\0' || strlen(m->args[0]) >= APP_ID_LEN) reply_err(r, n, ERR_BAD_ARGS);
        else reply_err(r, n, ERR_APPS_FULL);
        return;
    }
    char payload[128];
    snprintf(payload, sizeof payload, "%s|%s|%s|%s",
             device_type_to_str(rt->dev.base.type), rt->dev.base.id,
             state_str(rt->dev.base.state), token);
    reply_ok(r, n, payload);
}

/* ---- PASSWD|app_id|token|old|new ---- */
static void cmd_passwd(device_rt_t *rt, const message_t *m, char *r, size_t n) {
    if (check_argc(m, 4, r, n) < 0 || check_auth(rt, m, r, n) < 0) return;
    if (strcmp(m->args[2], rt->dev.base.password) != 0) {
        reply_err(r, n, ERR_AUTH_FAILED);
        return;
    }
    const char *np = m->args[3];
    if (np[0] == '\0' || strlen(np) > PASSWORD_MAX) { reply_err(r, n, ERR_BAD_ARGS); return; }
    snprintf(rt->dev.base.password, sizeof rt->dev.base.password, "%.*s", (int)PASSWORD_MAX, np);
    reply_ok(r, n, NULL);
}

/* ---- POWER|app_id|token|ON|OFF ---- */
static void cmd_power(device_rt_t *rt, const message_t *m, char *r, size_t n) {
    if (check_argc(m, 3, r, n) < 0 || check_auth(rt, m, r, n) < 0) return;
    device_t *d = &rt->dev;
    if (d->base.type == DEV_SENSOR) { reply_err(r, n, ERR_NOT_SUPPORTED); return; }

    int on;
    if (strcmp(m->args[2], ON_STR) == 0) on = 1;
    else if (strcmp(m->args[2], OFF_STR) == 0) on = 0;
    else { reply_err(r, n, ERR_BAD_ARGS); return; }

    if (on) {
        if (d->base.type == DEV_PUMP) sim_pump_start(&d->base.state, &rt->sim);   /* chay T gio */
        else d->base.state = STATE_ON;
    } else {
        d->base.state = STATE_OFF;
        rt->manual_run = 0;   /* tat may thi dung ca chay truc tiep */
    }
    reply_ok(r, n, state_str(d->base.state));
}

/* ---- RUN|app_id|token|ON|OFF (quat, dieu khien truc tiep) ---- */
static void cmd_run(device_rt_t *rt, const message_t *m, char *r, size_t n) {
    if (check_argc(m, 3, r, n) < 0 || check_auth(rt, m, r, n) < 0) return;
    if (rt->dev.base.type != DEV_AERATOR) { reply_err(r, n, ERR_NOT_SUPPORTED); return; }
    if (strcmp(m->args[2], ON_STR) == 0) rt->manual_run = 1;
    else if (strcmp(m->args[2], OFF_STR) == 0) rt->manual_run = 0;
    else { reply_err(r, n, ERR_BAD_ARGS); return; }
    reply_ok(r, n, rt->manual_run ? ON_STR : OFF_STR);
}

/* ---- FEED|app_id|token (may cho an, dieu khien truc tiep) ---- */
static void cmd_feed(device_rt_t *rt, const message_t *m, char *r, size_t n) {
    if (check_argc(m, 2, r, n) < 0 || check_auth(rt, m, r, n) < 0) return;
    if (rt->dev.base.type != DEV_FEEDER) { reply_err(r, n, ERR_NOT_SUPPORTED); return; }
    double kg = sim_feed_now(&rt->dev.params.feeder, &rt->sim);
    char payload[32];
    snprintf(payload, sizeof payload, "%g", kg);
    reply_ok(r, n, payload);
}

/* ---- SETPUMP|app_id|token|V|T ---- */
static void cmd_setpump(device_rt_t *rt, const message_t *m, char *r, size_t n) {
    if (check_argc(m, 4, r, n) < 0 || check_auth(rt, m, r, n) < 0) return;
    if (rt->dev.base.type != DEV_PUMP) { reply_err(r, n, ERR_NOT_SUPPORTED); return; }
    pump_params_t p;
    if (params_parse_number(m->args[2], 0.01, 1000.0, &p.flow) < 0 ||
        params_parse_number(m->args[3], 0.01, 24.0, &p.duration) < 0) {
        reply_err(r, n, ERR_BAD_ARGS);
        return;
    }
    rt->dev.params.pump = p;
    reply_ok(r, n, NULL);
}

/* ---- SETAERATOR|app_id|token|C|HH:MM-HH:MM,... ---- */
static void cmd_setaerator(device_rt_t *rt, const message_t *m, char *r, size_t n) {
    if (check_argc(m, 4, r, n) < 0 || check_auth(rt, m, r, n) < 0) return;
    if (rt->dev.base.type != DEV_AERATOR) { reply_err(r, n, ERR_NOT_SUPPORTED); return; }

    double rpm;
    aerator_params_t a = rt->dev.params.aerator;
    if (params_parse_number(m->args[2], 1, 3000, &rpm) < 0 || rpm != (double)(long)rpm ||
        params_parse_ranges(m->args[3], &a) < 0) {
        reply_err(r, n, ERR_BAD_ARGS);
        return;
    }
    a.rpm = (int)rpm;
    rt->dev.params.aerator = a;
    reply_ok(r, n, NULL);
}

/* ---- SETPH|app_id|token|Wca|pHmin ---- */
static void cmd_setph(device_rt_t *rt, const message_t *m, char *r, size_t n) {
    if (check_argc(m, 4, r, n) < 0 || check_auth(rt, m, r, n) < 0) return;
    if (rt->dev.base.type != DEV_PH) { reply_err(r, n, ERR_NOT_SUPPORTED); return; }
    ph_params_t p;
    if (params_parse_number(m->args[2], 0.01, 1000.0, &p.lime_amount) < 0 ||
        params_parse_number(m->args[3], 4.0, 10.0, &p.ph_min) < 0) {
        reply_err(r, n, ERR_BAD_ARGS);
        return;
    }
    rt->dev.params.ph = p;
    reply_ok(r, n, NULL);
}

/* ---- SETFEEDER|app_id|token|Wf|HH:MM,... ---- */
static void cmd_setfeeder(device_rt_t *rt, const message_t *m, char *r, size_t n) {
    if (check_argc(m, 4, r, n) < 0 || check_auth(rt, m, r, n) < 0) return;
    if (rt->dev.base.type != DEV_FEEDER) { reply_err(r, n, ERR_NOT_SUPPORTED); return; }
    feeder_params_t f = rt->dev.params.feeder;
    if (params_parse_number(m->args[2], 0.01, 1000.0, &f.amount) < 0 ||
        params_parse_times(m->args[3], &f) < 0) {
        reply_err(r, n, ERR_BAD_ARGS);
        return;
    }
    rt->dev.params.feeder = f;
    reply_ok(r, n, NULL);
}

/* ---- INFO|app_id|token : trang thai, thong so, gia tri do cua thiet bi ---- */
static void cmd_info(device_rt_t *rt, const message_t *m, char *r, size_t n) {
    if (check_argc(m, 2, r, n) < 0 || check_auth(rt, m, r, n) < 0) return;
    const device_t *d = &rt->dev;
    char sched[128], times[128];
    size_t pos = 0;
    snprintf(r, n, "%s", CMD_OK);
    pos = strlen(r);

    switch (d->base.type) {
    case DEV_SENSOR:
        addf(r, n, &pos, "|SAL=%.2f|O2=%.2f|PH=%.2f",
             rt->env.salinity, rt->env.oxygen, rt->env.ph);
        break;
    case DEV_PUMP:
        addf(r, n, &pos, "|STATE=%s|V=%g|T=%g|RUN_H=%.2f|VOL=%.2f",
             state_str(d->base.state), d->params.pump.flow, d->params.pump.duration,
             rt->sim.pump_run_h, rt->sim.pump_volume_m3);
        break;
    case DEV_AERATOR:
        if (params_format_ranges(&d->params.aerator, sched, sizeof sched) < 0) sched[0] = '\0';
        addf(r, n, &pos, "|STATE=%s|RUN=%d|MANUAL=%d|RPM=%d|SCHED=%s",
             state_str(d->base.state), rt->aer_running, rt->manual_run,
             d->params.aerator.rpm, sched);
        break;
    case DEV_PH:
        addf(r, n, &pos, "|STATE=%s|PH=%.2f|WCA=%g|PHMIN=%g|DOSES=%d|LIME_KG=%.2f",
             state_str(d->base.state), rt->env.ph, d->params.ph.lime_amount, d->params.ph.ph_min,
             rt->sim.lime_count, rt->sim.lime_total_kg);
        break;
    case DEV_FEEDER:
        if (params_format_times(&d->params.feeder, times, sizeof times) < 0) times[0] = '\0';
        addf(r, n, &pos, "|STATE=%s|WF=%g|TIMES=%s|FED_N=%d|FED_KG=%.2f",
             state_str(d->base.state), d->params.feeder.amount, times,
             rt->sim.feed_count, rt->sim.feed_total_kg);
        break;
    default:
        reply_err(r, n, ERR_NOT_SUPPORTED);
        break;
    }
}

/* ---- Ghi log: chi ghi ten lenh, ID ung dung va ket qua. Khong ghi mat khau, token, tham so khac. ---- */
static void log_cmd(device_rt_t *rt, const message_t *m, const char *reply) {
    if (!rt->log_fn) return;
    char status[64];
    if (strncmp(reply, CMD_ERR "|", 4) == 0) snprintf(status, sizeof status, "%s", reply);
    else snprintf(status, sizeof status, "%s", "OK");
    char msg[192];
    snprintf(msg, sizeof msg, "LENH %.32s app=%.64s -> %.80s", m->cmd, m->argc > 0 ? m->args[0] : "-", status);
    rt_log(rt, msg);
}

int handler_process(device_rt_t *rt, const char *line, char *reply, size_t reply_size) {
    message_t m;
    if (msg_parse(line, &m) < 0) {
        reply_err(reply, reply_size, ERR_BAD_ARGS);
        rt_log(rt, "LENH KHONG HOP LE");
        return 0;
    }

    if      (strcmp(m.cmd, CMD_CONNECT) == 0)    cmd_connect(rt, &m, reply, reply_size);
    else if (strcmp(m.cmd, CMD_PASSWD) == 0)     cmd_passwd(rt, &m, reply, reply_size);
    else if (strcmp(m.cmd, CMD_POWER) == 0)      cmd_power(rt, &m, reply, reply_size);
    else if (strcmp(m.cmd, CMD_RUN) == 0)        cmd_run(rt, &m, reply, reply_size);
    else if (strcmp(m.cmd, CMD_FEED) == 0)       cmd_feed(rt, &m, reply, reply_size);
    else if (strcmp(m.cmd, CMD_SETPUMP) == 0)    cmd_setpump(rt, &m, reply, reply_size);
    else if (strcmp(m.cmd, CMD_SETAERATOR) == 0) cmd_setaerator(rt, &m, reply, reply_size);
    else if (strcmp(m.cmd, CMD_SETPH) == 0)      cmd_setph(rt, &m, reply, reply_size);
    else if (strcmp(m.cmd, CMD_SETFEEDER) == 0)  cmd_setfeeder(rt, &m, reply, reply_size);
    else if (strcmp(m.cmd, CMD_INFO) == 0)       cmd_info(rt, &m, reply, reply_size);
    else reply_err(reply, reply_size, ERR_UNKNOWN_CMD);

    log_cmd(rt, &m, reply);
    return 0;
}
