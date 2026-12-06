#include "common/params.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int params_parse_hhmm(const char *s, int *minute) {
    int h, m, n = 0;
    if (!s || strlen(s) != 5 || s[2] != ':') return -1;
    for (int i = 0; i < 5; i++) if (i != 2 && (s[i] < '0' || s[i] > '9')) return -1;
    if (sscanf(s, "%2d:%2d%n", &h, &m, &n) != 2 || n != 5) return -1;
    if (h < 0 || h > 23 || m < 0 || m > 59) return -1;
    *minute = h * 60 + m;
    return 0;
}

/* Tach 1 phan tu "HH:MM" tu chuoi, tra ve con tro phan tiep theo (sau dau ph/ngan cach) */
static int next_token(const char **p, char *buf, size_t n, char sep) {
    const char *e = strchr(*p, sep);
    size_t len = e ? (size_t)(e - *p) : strlen(*p);
    if (len == 0 || len >= n) return -1;
    memcpy(buf, *p, len);
    buf[len] = '\0';
    *p = e ? e + 1 : NULL;
    return 0;
}

int params_parse_ranges(const char *s, aerator_params_t *a) {
    memset(a->ranges, 0, sizeof a->ranges);
    a->range_count = 0;
    if (!s || s[0] == '\0') return 0;

    const char *p = s;
    while (p) {
        char item[16];
        if (a->range_count >= MAX_SCHEDULES) return -1;
        if (next_token(&p, item, sizeof item, ',') < 0) return -1;
        char *dash = strchr(item, '-');
        if (!dash) return -1;
        *dash = '\0';
        int start, end;
        if (params_parse_hhmm(item, &start) < 0 || params_parse_hhmm(dash + 1, &end) < 0) return -1;
        if (start == end) return -1;
        a->ranges[a->range_count].start_min = start;
        a->ranges[a->range_count].end_min = end;
        a->range_count++;
    }
    return 0;
}

int params_parse_times(const char *s, feeder_params_t *f) {
    memset(f->times, 0, sizeof f->times);
    f->time_count = 0;
    if (!s || s[0] == '\0') return 0;

    const char *p = s;
    while (p) {
        char item[16];
        if (f->time_count >= MAX_SCHEDULES) return -1;
        if (next_token(&p, item, sizeof item, ',') < 0) return -1;
        int t;
        if (params_parse_hhmm(item, &t) < 0) return -1;
        f->times[f->time_count++] = t;
    }
    return 0;
}

int params_parse_number(const char *s, double lo, double hi, double *out) {
    if (!s || s[0] == '\0') return -1;
    char *end;
    double v = strtod(s, &end);
    if (*end != '\0' || !isfinite(v) || v < lo || v > hi) return -1;
    *out = v;
    return 0;
}

int params_format_hhmm(int minute, char *out, size_t n) {
    if (minute < 0 || minute >= MINUTES_PER_DAY || n < 6) return -1;
    snprintf(out, n, "%02d:%02d", minute / 60, minute % 60);
    return 0;
}

int params_format_ranges(const aerator_params_t *a, char *out, size_t n) {
    size_t pos = 0;
    if (n == 0) return -1;
    out[0] = '\0';
    for (int i = 0; i < a->range_count && i < MAX_SCHEDULES; i++) {
        char s[6], e[6];
        if (params_format_hhmm(a->ranges[i].start_min, s, sizeof s) < 0 ||
            params_format_hhmm(a->ranges[i].end_min, e, sizeof e) < 0) return -1;
        int w = snprintf(out + pos, n - pos, "%s%s-%s", i ? "," : "", s, e);
        if (w < 0 || (size_t)w >= n - pos) return -1;
        pos += (size_t)w;
    }
    return 0;
}

int params_format_times(const feeder_params_t *f, char *out, size_t n) {
    size_t pos = 0;
    if (n == 0) return -1;
    out[0] = '\0';
    for (int i = 0; i < f->time_count && i < MAX_SCHEDULES; i++) {
        char t[6];
        if (params_format_hhmm(f->times[i], t, sizeof t) < 0) return -1;
        int w = snprintf(out + pos, n - pos, "%s%s", i ? "," : "", t);
        if (w < 0 || (size_t)w >= n - pos) return -1;
        pos += (size_t)w;
    }
    return 0;
}
