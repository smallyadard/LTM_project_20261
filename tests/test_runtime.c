#include <math.h>
#include <stdio.h>
#include <string.h>
#include "device/runtime.h"

static int passed = 0, total = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)
#define PASS(name) do { printf("  ok  %s\n", name); passed++; } while (0)
#define NEAR(a, b) (fabs((a) - (b)) < 1e-6)

static void mk(device_rt_t *rt, device_type_t type, double speed) {
    device_t d;
    device_init(&d, type, "DEV-000001", NULL);
    device_rt_init(rt, &d, speed, 7);
}

static int t_aerator_schedule(void) {
    device_rt_t rt; mk(&rt, DEV_AERATOR, 1.0);
    rt.dev.params.aerator.ranges[0].start_min = 360;   /* 06:00 */
    rt.dev.params.aerator.ranges[0].end_min = 420;     /* 07:00 */
    rt.dev.params.aerator.range_count = 1;

    device_rt_tick(&rt, 400, 0.0);
    CHECK(rt.aer_running == 0);                         /* dang TAT: khong chay du trong khoang lich */
    rt.dev.base.state = STATE_ON;
    device_rt_tick(&rt, 300, 0.0);  CHECK(rt.aer_running == 0);
    device_rt_tick(&rt, 400, 0.0);  CHECK(rt.aer_running == 1);
    device_rt_tick(&rt, 430, 0.0);  CHECK(rt.aer_running == 0);
    PASS("scheduler: aerator follows its window only when ON"); return 0;
}

static int t_direct_does_not_break_schedule(void) {
    device_rt_t rt; mk(&rt, DEV_AERATOR, 1.0);
    rt.dev.params.aerator.ranges[0].start_min = 360;
    rt.dev.params.aerator.ranges[0].end_min = 420;
    rt.dev.params.aerator.range_count = 1;
    rt.dev.base.state = STATE_ON;

    device_rt_tick(&rt, 400, 0.0);
    CHECK(rt.aer_running == 1);
    rt.manual_run = 0;                                  /* RUN OFF khi dang trong lich */
    device_rt_tick(&rt, 400, 0.0);
    CHECK(rt.aer_running == 1);                         /* lich van con: van chay */
    device_rt_tick(&rt, 430, 0.0);
    CHECK(rt.aer_running == 0);                         /* het lich thi dung */

    rt.manual_run = 1;                                  /* chay truc tiep ngoai gio */
    device_rt_tick(&rt, 300, 0.0);
    CHECK(rt.aer_running == 1);
    rt.manual_run = 0;
    device_rt_tick(&rt, 300, 0.0);
    CHECK(rt.aer_running == 0);
    PASS("scheduler: direct RUN does not cancel schedule and vice versa"); return 0;
}

static int t_feeder_schedule(void) {
    device_rt_t rt; mk(&rt, DEV_FEEDER, 1.0);
    rt.dev.params.feeder.amount = 0.5;
    rt.dev.params.feeder.times[0] = 480;
    rt.dev.params.feeder.times[1] = 1080;
    rt.dev.params.feeder.time_count = 2;
    rt.dev.base.state = STATE_ON;

    device_rt_tick(&rt, 470, 0.0);                      /* moc dau tien */
    device_rt_tick(&rt, 480, 0.0);
    CHECK(rt.sim.feed_count == 1 && NEAR(rt.sim.feed_total_kg, 0.5));
    device_rt_tick(&rt, 481, 0.0);
    device_rt_tick(&rt, 1080, 0.0);
    CHECK(rt.sim.feed_count == 2 && NEAR(rt.sim.feed_total_kg, 1.0));

    rt.dev.base.state = STATE_OFF;                      /* tat: khong cho an */
    device_rt_tick(&rt, 1100, 0.0);
    rt.dev.base.state = STATE_ON;                       /* bat lai sau moc: khong bu lai */
    device_rt_tick(&rt, 1200, 0.0);
    device_rt_tick(&rt, 1210, 0.0);
    CHECK(rt.sim.feed_count == 2);
    PASS("scheduler: feeder fires at times, OFF stops it, no catch-up on re-enable"); return 0;
}

static int t_pump_run(void) {
    device_rt_t rt; mk(&rt, DEV_PUMP, 1.0);
    rt.dev.params.pump.flow = 10.0;
    rt.dev.params.pump.duration = 1.0;
    sim_pump_start(&rt.dev.base.state, &rt.sim);        /* POWER ON */

    device_rt_tick(&rt, 0, 0.5);
    CHECK(rt.dev.base.state == STATE_ON && NEAR(rt.sim.pump_volume_m3, 5.0));
    device_rt_tick(&rt, 0, 0.5);
    CHECK(rt.dev.base.state == STATE_OFF && NEAR(rt.sim.pump_volume_m3, 10.0));   /* du T = 1 gio */
    PASS("scheduler: pump runs for T hours then stops by itself"); return 0;
}

static int t_pump_speed(void) {
    device_rt_t rt; mk(&rt, DEV_PUMP, 3600.0);          /* 1 giay thuc = 1 gio mo phong */
    rt.dev.params.pump.flow = 10.0;
    rt.dev.params.pump.duration = 1.0;
    sim_pump_start(&rt.dev.base.state, &rt.sim);
    device_rt_tick(&rt, 0, 1.0 / 3600.0);
    CHECK(rt.dev.base.state == STATE_OFF && NEAR(rt.sim.pump_volume_m3, 10.0));
    PASS("scheduler: speed factor scales pump time"); return 0;
}

static int t_ph_dose(void) {
    device_rt_t rt; mk(&rt, DEV_PH, 1.0);
    rt.dev.params.ph.lime_amount = 1.0;
    rt.dev.params.ph.ph_min = 6.5;
    rt.dev.base.state = STATE_ON;

    rt.env.ph = 6.0;
    device_rt_tick(&rt, 0, 0.0);
    CHECK(rt.sim.lime_count == 1 && rt.env.ph > 6.0);   /* pH < pHmin: phun 1 lan */
    device_rt_tick(&rt, 0, 0.001);                       /* con trong thoi gian cho */
    CHECK(rt.sim.lime_count == 1);
    device_rt_tick(&rt, 0, 0.02);
    device_rt_tick(&rt, 0, 0.0);                         /* het thoi gian cho, pH van thap */
    CHECK(rt.sim.lime_count == 2);

    device_rt_t ok; mk(&ok, DEV_PH, 1.0);
    ok.dev.base.state = STATE_ON;
    ok.env.ph = 7.5;
    device_rt_tick(&ok, 0, 0.0);
    CHECK(ok.sim.lime_count == 0);                       /* pH dat: khong phun */

    device_rt_t off; mk(&off, DEV_PH, 1.0);
    off.env.ph = 5.0;
    device_rt_tick(&off, 0, 0.0);
    CHECK(off.sim.lime_count == 0);                      /* tat thi khong can bang */
    PASS("scheduler: pH dosing only when ON, below pHmin, with cooldown"); return 0;
}

int main(void) {
    int (*tests[])(void) = { t_aerator_schedule, t_direct_does_not_break_schedule, t_feeder_schedule,
        t_pump_run, t_pump_speed, t_ph_dose };
    total = (int)(sizeof tests / sizeof tests[0]);
    for (int i = 0; i < total; i++) if (tests[i]()) return 1;
    printf("%d/%d tests passed\n", passed, total);
    return 0;
}
