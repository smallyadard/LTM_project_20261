#include <stdio.h>
#include <time.h>
#include <unistd.h>
#include "common/linebuf.h"
#include "common/protocol.h"
#include "device/config.h"
#include "device/devlog.h"
#include "device/handler.h"
#include "device/runtime.h"
#include "device/scan_listener.h"
#include "device/server.h"

static device_config_t cfg;
static device_rt_t     rt;
static server_t        srv;
static devlog_t        dlog;

static void on_scan_readable(int fd, void *user) {
    (void)user;
    scan_listener_handle(fd, &rt.dev.base, srv.port);
}

/* Moi dong lenh tu controller -> handler -> tra loi. */
static int on_line(server_t *s, int idx, const char *line, void *user) {
    (void)user;
    char reply[LINE_MAX_LEN + 1];
    handler_process(&rt, line, reply, sizeof reply);
    server_send(s, idx, reply);
    return 0;
}

static double mono_seconds(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

/* Phut hien tai trong ngay theo gio may (dung cho lich quat va cho an). */
static int minute_of_day(void) {
    time_t t = time(NULL);
    struct tm lt;
    localtime_r(&t, &lt);
    return lt.tm_hour * 60 + lt.tm_min;
}

int main(int argc, char **argv) {
    if (config_parse(argc, argv, &cfg) < 0) {
        config_usage(argv[0]);
        return 1;
    }
    if (server_open(&srv, cfg.tcp_port) < 0) {
        perror("server_open");
        return 1;
    }
    int udp = scan_listener_open(cfg.udp_port);
    if (udp < 0) {
        perror("scan_listener_open");
        return 1;
    }
    server_set_aux(&srv, udp, on_scan_readable, NULL);

    device_rt_init(&rt, &cfg.dev, cfg.speed, (unsigned)time(NULL) ^ (unsigned)getpid());

    /* Nhat ky: moi su kien (lenh, lich, bom, pH, cho an) ghi vao <log_dir>/<ID>.log */
    if (devlog_open(&dlog, cfg.log_dir, cfg.dev.base.id) < 0) {
        perror("devlog_open");
        return 1;
    }
    rt.log_fn = devlog_sink;
    rt.log_ctx = &dlog;
    rt_log(&rt, "KHOI DONG");

    printf("[%s] %s | TCP %d | scan UDP %d | speed x%g | log %s/%s.log\n", cfg.dev.base.id,
           device_type_to_str(cfg.dev.base.type), srv.port, cfg.udp_port, cfg.speed,
           cfg.log_dir, cfg.dev.base.id);
    fflush(stdout);

    /* Vong lap chinh: nhan lenh va, moi giay thuc, cho mo phong troi them 1 buoc (lich + bom + pH). */
    double last = mono_seconds();
    for (;;) {
        if (server_run_once(&srv, 200, on_line, NULL) < 0) {
            perror("poll");
            return 1;
        }
        double now = mono_seconds();
        if (now - last >= 1.0) {
            device_rt_tick(&rt, minute_of_day(), (now - last) / 3600.0);
            last = now;
        }
    }
}
