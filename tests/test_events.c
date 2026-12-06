#include <stdio.h>
#include <string.h>
#include "device/runtime.h"

static int passed = 0, total = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)
#define PASS(name) do { printf("  ok  %s\n", name); passed++; } while (0)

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

static void mk(device_rt_t *rt, device_type_t type, double speed) {
    device_t d;
    device_init(&d, type, "DEV-EV01", NULL);
    device_rt_init(rt, &d, speed, 3);
    rt->log_fn = cap_sink;
    caplen = 0;
    cap[0] = '\0';
}

static int t_pump_events(void) {
    device_rt_t rt; mk(&rt, DEV_PUMP, 1.0);
    rt.dev.params.pump.flow = 10.0;
    rt.dev.params.pump.duration = 1.0;
    sim_pump_start(&rt.dev.base.state, &rt.sim);
    device_rt_tick(&rt, 0, 0.5);
    CHECK(strstr(cap, "BOM") == NULL);                    /* chua het T gio: chua ghi */
    device_rt_tick(&rt, 0, 0.5);
    CHECK(strstr(cap, "BOM: het thoi gian T, tu tat") != NULL);
    PASS("events: pump logs when it stops after T hours"); return 0;
}

static int t_aerator_events(void) {
    device_rt_t rt; mk(&rt, DEV_AERATOR, 1.0);
    rt.dev.params.aerator.ranges[0].start_min = 360;
    rt.dev.params.aerator.ranges[0].end_min = 420;
    rt.dev.params.aerator.range_count = 1;
    rt.dev.base.state = STATE_ON;
    device_rt_tick(&rt, 300, 0.0);
    CHECK(strstr(cap, "QUAT") == NULL);                   /* khong doi trang thai: khong ghi */
    device_rt_tick(&rt, 400, 0.0);
    CHECK(strstr(cap, "QUAT: bat") != NULL);
    device_rt_tick(&rt, 430, 0.0);
    CHECK(strstr(cap, "QUAT: tat") != NULL);
    PASS("events: aerator logs only on start/stop transitions"); return 0;
}

static int t_feeder_events(void) {
    device_rt_t rt; mk(&rt, DEV_FEEDER, 1.0);
    rt.dev.params.feeder.amount = 0.5;
    rt.dev.params.feeder.times[0] = 480;
    rt.dev.params.feeder.time_count = 1;
    rt.dev.base.state = STATE_ON;
    device_rt_tick(&rt, 470, 0.0);
    device_rt_tick(&rt, 480, 0.0);
    CHECK(strstr(cap, "CHO AN: 0.50 kg") != NULL);
    PASS("events: feeder logs each scheduled feeding"); return 0;
}

static int t_ph_events(void) {
    device_rt_t rt; mk(&rt, DEV_PH, 1.0);
    rt.dev.params.ph.lime_amount = 1.0;
    rt.dev.params.ph.ph_min = 6.5;
    rt.dev.base.state = STATE_ON;
    rt.env.ph = 6.0;
    device_rt_tick(&rt, 0, 0.0);
    CHECK(strstr(cap, "PH: phun voi 1.00 kg") != NULL);
    PASS("events: pH logs each dosing"); return 0;
}

int main(void) {
    int (*tests[])(void) = { t_pump_events, t_aerator_events, t_feeder_events, t_ph_events };
    total = (int)(sizeof tests / sizeof tests[0]);
    for (int i = 0; i < total; i++) if (tests[i]()) return 1;
    printf("%d/%d tests passed\n", passed, total);
    return 0;
}
