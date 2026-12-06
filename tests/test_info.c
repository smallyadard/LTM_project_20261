#include <stdio.h>
#include <string.h>
#include "common/linebuf.h"
#include "common/message.h"
#include "common/protocol.h"
#include "device/handler.h"

static int passed = 0, total = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)
#define PASS(name) do { printf("  ok  %s\n", name); passed++; } while (0)

/* Bat su kien log de kiem tra noi dung ghi lai */
static char cap[4096];
static size_t caplen;
static void cap_sink(void *ctx, const char *msg) {
    (void)ctx;
    size_t n = strlen(msg);
    if (caplen + n + 2 < sizeof cap) {
        memcpy(cap + caplen, msg, n);
        caplen += n;
        cap[caplen++] = '\n';
        cap[caplen] = '\0';
    }
}

static void send(device_rt_t *rt, const char *line, char *rep) {
    handler_process(rt, line, rep, LINE_MAX_LEN + 1);
}

static void mk(device_rt_t *rt, device_type_t type) {
    device_t d;
    device_init(&d, type, "DEV-INFO01", NULL);
    device_rt_init(rt, &d, 1.0, 9);
    rt->log_fn = cap_sink;
    rt->log_ctx = NULL;
    caplen = 0;
    cap[0] = '\0';
}

static int connect_app(device_rt_t *rt, const char *app, char *tok) {
    char line[128], rep[LINE_MAX_LEN + 1];
    snprintf(line, sizeof line, "CONNECT|%s|%s", app, rt->dev.base.password);
    send(rt, line, rep);
    message_t m;
    if (msg_parse(rep, &m) < 0 || strcmp(m.cmd, CMD_OK) != 0 || m.argc != 4) return -1;
    memcpy(tok, m.args[3], strlen(m.args[3]) + 1);
    return 0;
}

static int t_info_per_type(void) {
    char tok[TOKEN_LEN], line[256], rep[LINE_MAX_LEN + 1];

    device_rt_t s; mk(&s, DEV_SENSOR);
    CHECK(connect_app(&s, "a", tok) == 0);
    snprintf(line, sizeof line, "INFO|a|%s", tok);
    send(&s, line, rep);
    CHECK(strncmp(rep, "OK|SAL=", 7) == 0 && strstr(rep, "|O2=") && strstr(rep, "|PH="));

    device_rt_t p; mk(&p, DEV_PUMP);
    CHECK(connect_app(&p, "a", tok) == 0);
    snprintf(line, sizeof line, "SETPUMP|a|%s|5|2", tok);
    send(&p, line, rep);
    snprintf(line, sizeof line, "INFO|a|%s", tok);
    send(&p, line, rep);
    CHECK(strstr(rep, "|STATE=OFF") && strstr(rep, "|V=5") && strstr(rep, "|T=2") && strstr(rep, "|VOL=0.00"));

    device_rt_t a; mk(&a, DEV_AERATOR);
    CHECK(connect_app(&a, "a", tok) == 0);
    snprintf(line, sizeof line, "SETAERATOR|a|%s|60|06:00-07:00,22:00-05:00", tok);
    send(&a, line, rep);
    snprintf(line, sizeof line, "INFO|a|%s", tok);
    send(&a, line, rep);
    CHECK(strstr(rep, "|RPM=60") && strstr(rep, "|SCHED=06:00-07:00,22:00-05:00") && strstr(rep, "|RUN=0"));

    device_rt_t ph; mk(&ph, DEV_PH);
    CHECK(connect_app(&ph, "a", tok) == 0);
    snprintf(line, sizeof line, "SETPH|a|%s|1.5|6.8", tok);
    send(&ph, line, rep);
    snprintf(line, sizeof line, "INFO|a|%s", tok);
    send(&ph, line, rep);
    CHECK(strstr(rep, "|WCA=1.5") && strstr(rep, "|PHMIN=6.8") && strstr(rep, "|DOSES=0"));

    device_rt_t fd; mk(&fd, DEV_FEEDER);
    CHECK(connect_app(&fd, "a", tok) == 0);
    snprintf(line, sizeof line, "SETFEEDER|a|%s|0.8|08:00,17:00", tok);
    send(&fd, line, rep);
    snprintf(line, sizeof line, "FEED|a|%s", tok);
    send(&fd, line, rep);
    snprintf(line, sizeof line, "INFO|a|%s", tok);
    send(&fd, line, rep);
    CHECK(strstr(rep, "|WF=0.8") && strstr(rep, "|TIMES=08:00,17:00") && strstr(rep, "|FED_N=1") && strstr(rep, "|FED_KG=0.80"));
    PASS("info: each device type reports its status, parameters and readings"); return 0;
}

static int t_info_needs_token(void) {
    device_rt_t rt; mk(&rt, DEV_PH);
    char tok[TOKEN_LEN], rep[LINE_MAX_LEN + 1];
    CHECK(connect_app(&rt, "a", tok) == 0);
    send(&rt, "INFO|a|khong-dung", rep);
    CHECK(strcmp(rep, "ERR|AUTH_REQUIRED") == 0);
    PASS("info: requires a valid token like other commands"); return 0;
}

static int t_log_no_secrets(void) {
    device_rt_t rt; mk(&rt, DEV_PUMP);
    char tok[TOKEN_LEN], line[256], rep[LINE_MAX_LEN + 1];
    CHECK(connect_app(&rt, "appA", tok) == 0);
    /* Doi mat khau sang chuoi de nhan dien trong log */
    snprintf(line, sizeof line, "PASSWD|appA|%s|123456|BiMatMoi42", tok);
    send(&rt, line, rep);
    CHECK(strcmp(rep, "OK") == 0);
    snprintf(line, sizeof line, "INFO|appA|%s", tok);
    send(&rt, line, rep);

    CHECK(strstr(cap, "LENH PASSWD app=appA -> OK") != NULL);
    CHECK(strstr(cap, "LENH INFO app=appA -> OK") != NULL);
    CHECK(strstr(cap, "BiMatMoi42") == NULL && strstr(cap, "123456") == NULL);   /* khong ghi mat khau */
    CHECK(strstr(cap, tok) == NULL);                                               /* khong ghi token */

    send(&rt, "POWER|appA|sai|ON", rep);
    CHECK(strstr(cap, "LENH POWER app=appA -> ERR|AUTH_REQUIRED") != NULL);
    PASS("log: every command is logged, without passwords or tokens"); return 0;
}

int main(void) {
    int (*tests[])(void) = { t_info_per_type, t_info_needs_token, t_log_no_secrets };
    total = (int)(sizeof tests / sizeof tests[0]);
    for (int i = 0; i < total; i++) if (tests[i]()) return 1;
    printf("%d/%d tests passed\n", passed, total);
    return 0;
}
