#include "device/runtime.h"
#include <string.h>

void device_rt_init(device_rt_t *rt, const device_t *dev, double speed, unsigned seed) {
    memset(rt, 0, sizeof(*rt));
    rt->dev = *dev;
    sim_init(&rt->sim, seed);
    sensor_init_default(&rt->env);
    auth_init(&rt->auth);
    rt->speed = speed > 0.0 ? speed : 1.0;
}

void device_rt_tick(device_rt_t *rt, int now_min, double dt_hours) {
    device_t *d = &rt->dev;
    if (dt_hours < 0.0) dt_hours = 0.0;

    /* Moi truong troi nhe o moi loai thiet bi (gia tri do duoc cho sensor va pH) */
    sim_sensor_step(&rt->env, &rt->sim);

    switch (d->base.type) {
    case DEV_PUMP:
        /* Bom chi chay khi duoc bat (POWER ON / sim_pump_start), tu tat sau T gio */
        if (d->base.state == STATE_ON) {
            sim_pump_tick(&d->params.pump, &d->base.state, &rt->sim, dt_hours * rt->speed);
        }
        break;

    case DEV_AERATOR:
        /* Quat chay khi chay truc tiep, hoac khi dang bat va nam trong khoang lich */
        rt->aer_running = rt->manual_run ||
            (d->base.state == STATE_ON && sim_aerator_scheduled(&d->params.aerator, now_min));
        break;

    case DEV_FEEDER:
        if (d->base.state == STATE_ON) {
            sim_feeder_tick(&d->params.feeder, &rt->sim, now_min);
        } else {
            /* Tat thi bo qua cac moc; lan bat sau se bat dau lai tu moc hien tai */
            rt->sim.feeder_started = 0;
        }
        break;

    case DEV_PH:
        if (rt->ph_cooldown_s > 0.0) {
            rt->ph_cooldown_s -= dt_hours * 3600.0;
        } else if (d->base.state == STATE_ON) {
            double lime = sim_ph_dose(&d->params.ph, rt->env.ph, &rt->sim);
            if (lime > 0.0) {
                rt->env.ph = sim_ph_apply_lime(rt->env.ph, lime);
                rt->ph_cooldown_s = 60.0;   /* cho pH on dinh truoc khi phun tiep */
            }
        }
        break;

    default:
        break;
    }
}
