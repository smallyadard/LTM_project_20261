#ifndef DEVLOG_H
#define DEVLOG_H
#include <stdio.h>

/* Nhat ky hoat dong cua 1 thiet bi: file <dir>/<ID>.log, ghi noi tiep (append).
 * Moi dong: "YYYY-MM-DD HH:MM:SS noi_dung". Khong ghi mat khau hay token. */
typedef struct {
    FILE *fp;
} devlog_t;

/* Tao thu muc (neu chua co) va mo file. 0: ok, -1: loi. */
int  devlog_open(devlog_t *l, const char *dir, const char *dev_id);
/* Ghi 1 dong co dau thoi gian. Ky tu xuong dong trong msg duoc thay bang khoang trang. */
void devlog_write(devlog_t *l, const char *msg);
void devlog_close(devlog_t *l);

/* Ham dung cho device_rt_t.log_fn (ctx la devlog_t *). */
void devlog_sink(void *ctx, const char *msg);

#endif
