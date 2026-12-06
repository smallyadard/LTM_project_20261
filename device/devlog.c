#include "device/devlog.h"
#include <errno.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

int devlog_open(devlog_t *l, const char *dir, const char *dev_id) {
    l->fp = NULL;
    if (!dir || !dev_id) return -1;
    if (mkdir(dir, 0755) < 0 && errno != EEXIST) return -1;

    char path[512];
    if (snprintf(path, sizeof path, "%s/%s.log", dir, dev_id) >= (int)sizeof path) return -1;
    l->fp = fopen(path, "a");
    return l->fp ? 0 : -1;
}

void devlog_write(devlog_t *l, const char *msg) {
    if (!l || !l->fp || !msg) return;

    time_t t = time(NULL);
    struct tm lt;
    localtime_r(&t, &lt);
    char stamp[32];
    strftime(stamp, sizeof stamp, "%Y-%m-%d %H:%M:%S", &lt);

    fprintf(l->fp, "%s ", stamp);
    for (const char *p = msg; *p; p++) fputc((*p == '\n' || *p == '\r') ? ' ' : *p, l->fp);
    fputc('\n', l->fp);
    fflush(l->fp);
}

void devlog_close(devlog_t *l) {
    if (l && l->fp) { fclose(l->fp); l->fp = NULL; }
}

void devlog_sink(void *ctx, const char *msg) {
    devlog_write((devlog_t *)ctx, msg);
}
