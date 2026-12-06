#ifndef DEVICE_RUNTIME_H
#define DEVICE_RUNTIME_H
#include "common/defaults.h"
#include "device/auth.h"
#include "device/sim.h"

/* Trang thai day du cua 1 thiet bi dang chay. Chi giu o 1 luong (vong lap chinh),
 * nen khong can khoa. */
typedef struct {
    device_t      dev;          /* id, loai, mat khau, trang thai ON/OFF, thong so */
    sim_state_t   sim;          /* bo sinh so, bo dem gio bom, tong thuc an... */
    sensor_data_t env;         /* gia tri moi truong dang do (moi loai thiet bi deu co) */
    auth_table_t  auth;         /* token cua cac ung dung da ket noi */
    int           manual_run;   /* 1: suc khi chay truc tiep (RUN ON), khong anh huong lich */
    int           aer_running;  /* quat dang chay (do lich hoac chay truc tiep) */
    double        speed;        /* he so tang toc thoi gian cho bom (mac dinh 1) */
    double        ph_cooldown_s;/* thoi gian cho (giay mo phong) truoc khi duoc phun voi lan nua */
    void        (*log_fn)(void *ctx, const char *msg);   /* nhan su kien (NULL = khong ghi) */
    void         *log_ctx;
} device_rt_t;

/* Gui 1 su kien toi log_fn neu co. */
void rt_log(device_rt_t *rt, const char *msg);

void device_rt_init(device_rt_t *rt, const device_t *dev, double speed, unsigned seed);

/* Mot buoc mo phong. now_min: phut trong ngay (0..1439). dt_hours: thoi gian thuc da troi (gio).
 * Bom va pH dung dt_hours * speed. Quat, cho an dung now_min nen khong bi anh huong boi speed. */
void device_rt_tick(device_rt_t *rt, int now_min, double dt_hours);

#endif
