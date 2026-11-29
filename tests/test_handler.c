#include <stdio.h>
#include <string.h>
#include "common/linebuf.h"
#include "common/message.h"
#include "common/protocol.h"
#include "device/handler.h"

static int passed = 0, total = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)
#define PASS(name) do { printf("  ok  %s\n", name); passed++; } while (0)

static void send(device_rt_t *rt, const char *line, char *rep) {
    handler_process(rt, line, rep, LINE_MAX_LEN + 1);
}

static void mk(device_rt_t *rt, device_type_t type) {
    device_t d;
    device_init(&d, type, "DEV-000001", NULL);   /* mat khau mac dinh 123456 */
    device_rt_init(rt, &d, 1.0, 42);
}

/* Ket noi bang app_id, tra ve token trong tok (33 byte). 0: ok */
static int connect_app(device_rt_t *rt, const char *app, char *tok) {
    char line[128], rep[LINE_MAX_LEN + 1];
    snprintf(line, sizeof line, "CONNECT|%s|%s", app, rt->dev.base.password);
    send(rt, line, rep);
    message_t m;
    if (msg_parse(rep, &m) < 0 || strcmp(m.cmd, CMD_OK) != 0 || m.argc != 4) return -1;
    memcpy(tok, m.args[3], strlen(m.args[3]) + 1);
    return 0;
}

static int is_err(const char *rep, const char *code) {
    char want[64];
    snprintf(want, sizeof want, "ERR|%s", code);
    return strcmp(rep, want) == 0;
}

static int t_connect_and_auth(void) {
    device_rt_t rt; mk(&rt, DEV_PUMP);
    char rep[LINE_MAX_LEN + 1], tok[TOKEN_LEN];

    send(&rt, "CONNECT|app1|sai", rep);
    CHECK(is_err(rep, ERR_AUTH_FAILED));

    CHECK(connect_app(&rt, "app1", tok) == 0);
    CHECK(strlen(tok) == TOKEN_LEN - 1);                    /* 32 ky tu hex */
    for (size_t i = 0; i < strlen(tok); i++) CHECK(strchr("0123456789ABCDEF", tok[i]) != NULL);

    send(&rt, "POWER|app1|sai-token|ON", rep);
    CHECK(is_err(rep, ERR_AUTH_REQUIRED));
    send(&rt, "POWER|app2|tok|ON", rep);                  /* sai app_id */
    CHECK(is_err(rep, ERR_AUTH_REQUIRED));

    char line[128];
    snprintf(line, sizeof line, "POWER|app1|%s|ON", tok);
    send(&rt, line, rep);
    CHECK(strcmp(rep, "OK|ON") == 0 && rt.dev.base.state == STATE_ON);

    /* Ket noi lai cung app_id: token cu khong con dung */
    char tok2[TOKEN_LEN];
    CHECK(connect_app(&rt, "app1", tok2) == 0 && strcmp(tok, tok2) != 0);
    snprintf(line, sizeof line, "POWER|app1|%s|OFF", tok);
    send(&rt, line, rep);
    CHECK(is_err(rep, ERR_AUTH_REQUIRED));
    snprintf(line, sizeof line, "POWER|app1|%s|OFF", tok2);
    send(&rt, line, rep);
    CHECK(strcmp(rep, "OK|OFF") == 0 && rt.dev.base.state == STATE_OFF);

    send(&rt, "NOPE|x", rep);
    CHECK(is_err(rep, ERR_UNKNOWN_CMD));
    PASS("handler: CONNECT checks password, token per app, re-connect invalidates old token"); return 0;
}

static int t_apps_full(void) {
    device_rt_t rt; mk(&rt, DEV_SENSOR);
    char tok[TOKEN_LEN], name[16], rep[LINE_MAX_LEN + 1], line[128];
    for (int i = 0; i < MAX_APPS; i++) {
        snprintf(name, sizeof name, "app%d", i);
        CHECK(connect_app(&rt, name, tok) == 0);
    }
    snprintf(line, sizeof line, "CONNECT|extra|%s", rt.dev.base.password);
    send(&rt, line, rep);
    CHECK(is_err(rep, ERR_APPS_FULL));
    PASS("handler: token table full -> APPS_FULL"); return 0;
}

static int t_passwd(void) {
    device_rt_t rt; mk(&rt, DEV_PH);
    char tok[TOKEN_LEN], line[160], rep[LINE_MAX_LEN + 1];
    CHECK(connect_app(&rt, "app1", tok) == 0);

    snprintf(line, sizeof line, "PASSWD|app1|%s|wrong|newpw", tok);
    send(&rt, line, rep);
    CHECK(is_err(rep, ERR_AUTH_FAILED) && strcmp(rt.dev.base.password, "123456") == 0);

    snprintf(line, sizeof line, "PASSWD|app1|%s|123456|", tok);   /* mat khau moi rong */
    send(&rt, line, rep);
    CHECK(is_err(rep, ERR_BAD_ARGS));

    snprintf(line, sizeof line, "PASSWD|app1|%s|123456|newpw", tok);
    send(&rt, line, rep);
    CHECK(strcmp(rep, "OK") == 0 && strcmp(rt.dev.base.password, "newpw") == 0);

    char tok2[TOKEN_LEN];
    snprintf(line, sizeof line, "CONNECT|app2|123456");
    send(&rt, line, rep);
    CHECK(is_err(rep, ERR_AUTH_FAILED));
    CHECK(connect_app(&rt, "app2", tok2) == 0);                    /* mat khau moi dung */
    PASS("handler: PASSWD needs old password and valid token"); return 0;
}

static int t_power_and_types(void) {
    char tok[TOKEN_LEN], line[160], rep[LINE_MAX_LEN + 1];

    device_rt_t sensor; mk(&sensor, DEV_SENSOR);
    CHECK(connect_app(&sensor, "a", tok) == 0);
    snprintf(line, sizeof line, "POWER|a|%s|ON", tok);
    send(&sensor, line, rep);
    CHECK(is_err(rep, ERR_NOT_SUPPORTED));

    device_rt_t pump; mk(&pump, DEV_PUMP);
    CHECK(connect_app(&pump, "a", tok) == 0);
    snprintf(line, sizeof line, "POWER|a|%s|MAYBE", tok);
    send(&pump, line, rep);
    CHECK(is_err(rep, ERR_BAD_ARGS));
    snprintf(line, sizeof line, "RUN|a|%s|ON", tok);
    send(&pump, line, rep);
    CHECK(is_err(rep, ERR_NOT_SUPPORTED));                      /* RUN chi cho quat */
    snprintf(line, sizeof line, "FEED|a|%s", tok);
    send(&pump, line, rep);
    CHECK(is_err(rep, ERR_NOT_SUPPORTED));                      /* FEED chi cho may cho an */
    PASS("handler: POWER/RUN/FEED rejected for wrong device types"); return 0;
}

static int t_setpump(void) {
    device_rt_t rt; mk(&rt, DEV_PUMP);
    char tok[TOKEN_LEN], line[160], rep[LINE_MAX_LEN + 1];
    CHECK(connect_app(&rt, "a", tok) == 0);

    snprintf(line, sizeof line, "SETPUMP|a|%s|5|2", tok);
    send(&rt, line, rep);
    CHECK(strcmp(rep, "OK") == 0 && rt.dev.params.pump.flow == 5.0 && rt.dev.params.pump.duration == 2.0);

    snprintf(line, sizeof line, "SETPUMP|a|%s|0|2", tok);
    send(&rt, line, rep);
    CHECK(is_err(rep, ERR_BAD_ARGS) && rt.dev.params.pump.flow == 5.0);   /* sai thi giu nguyen */

    snprintf(line, sizeof line, "SETPUMP|a|%s|5|25", tok);
    send(&rt, line, rep);
    CHECK(is_err(rep, ERR_BAD_ARGS));
    PASS("handler: SETPUMP sets V,T and rejects out of range"); return 0;
}

static int t_setaerator(void) {
    device_rt_t rt; mk(&rt, DEV_AERATOR);
    char tok[TOKEN_LEN], line[200], rep[LINE_MAX_LEN + 1];
    CHECK(connect_app(&rt, "a", tok) == 0);

    snprintf(line, sizeof line, "SETAERATOR|a|%s|60|06:00-07:00,22:00-05:00", tok);
    send(&rt, line, rep);
    CHECK(strcmp(rep, "OK") == 0 && rt.dev.params.aerator.rpm == 60 && rt.dev.params.aerator.range_count == 2);

    snprintf(line, sizeof line, "SETAERATOR|a|%s|60.5|06:00-07:00", tok);
    send(&rt, line, rep);
    CHECK(is_err(rep, ERR_BAD_ARGS));
    snprintf(line, sizeof line, "SETAERATOR|a|%s|60|08:00-08:00", tok);
    send(&rt, line, rep);
    CHECK(is_err(rep, ERR_BAD_ARGS) && rt.dev.params.aerator.range_count == 2);
    PASS("handler: SETAERATOR C (integer) and schedule validated"); return 0;
}

static int t_setph_setfeeder_feed(void) {
    char tok[TOKEN_LEN], line[200], rep[LINE_MAX_LEN + 1];

    device_rt_t ph; mk(&ph, DEV_PH);
    CHECK(connect_app(&ph, "a", tok) == 0);
    snprintf(line, sizeof line, "SETPH|a|%s|1.5|6.8", tok);
    send(&ph, line, rep);
    CHECK(strcmp(rep, "OK") == 0 && ph.dev.params.ph.lime_amount == 1.5 && ph.dev.params.ph.ph_min == 6.8);
    snprintf(line, sizeof line, "SETPH|a|%s|1.5|11", tok);
    send(&ph, line, rep);
    CHECK(is_err(rep, ERR_BAD_ARGS));

    device_rt_t fd; mk(&fd, DEV_FEEDER);
    CHECK(connect_app(&fd, "a", tok) == 0);
    snprintf(line, sizeof line, "SETFEEDER|a|%s|0.8|08:00,17:00", tok);
    send(&fd, line, rep);
    CHECK(strcmp(rep, "OK") == 0 && fd.dev.params.feeder.amount == 0.8 && fd.dev.params.feeder.time_count == 2);
    snprintf(line, sizeof line, "SETFEEDER|a|%s|0.8|08:00,,", tok);
    send(&fd, line, rep);
    CHECK(is_err(rep, ERR_BAD_ARGS));

    snprintf(line, sizeof line, "FEED|a|%s", tok);
    send(&fd, line, rep);
    CHECK(strcmp(rep, "OK|0.8") == 0 && fd.sim.feed_count == 1);
    PASS("handler: SETPH, SETFEEDER, direct FEED"); return 0;
}

static int t_run_aerator(void) {
    device_rt_t rt; mk(&rt, DEV_AERATOR);
    char tok[TOKEN_LEN], line[160], rep[LINE_MAX_LEN + 1];
    CHECK(connect_app(&rt, "a", tok) == 0);
    snprintf(line, sizeof line, "RUN|a|%s|ON", tok);
    send(&rt, line, rep);
    CHECK(strcmp(rep, "OK|ON") == 0 && rt.manual_run == 1);
    snprintf(line, sizeof line, "RUN|a|%s|OFF", tok);
    send(&rt, line, rep);
    CHECK(strcmp(rep, "OK|OFF") == 0 && rt.manual_run == 0);
    PASS("handler: RUN ON/OFF for aerator"); return 0;
}

int main(void) {
    int (*tests[])(void) = { t_connect_and_auth, t_apps_full, t_passwd, t_power_and_types,
        t_setpump, t_setaerator, t_setph_setfeeder_feed, t_run_aerator };
    total = (int)(sizeof tests / sizeof tests[0]);
    for (int i = 0; i < total; i++) if (tests[i]()) return 1;
    printf("%d/%d tests passed\n", passed, total);
    return 0;
}
