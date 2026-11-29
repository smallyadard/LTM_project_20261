#include <stdio.h>
#include <string.h>
#include "common/params.h"

static int passed = 0, total = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)
#define PASS(name) do { printf("  ok  %s\n", name); passed++; } while (0)

static int t_hhmm(void) {
    int m;
    CHECK(params_parse_hhmm("00:00", &m) == 0 && m == 0);
    CHECK(params_parse_hhmm("23:59", &m) == 0 && m == 1439);
    CHECK(params_parse_hhmm("07:05", &m) == 0 && m == 425);
    CHECK(params_parse_hhmm("24:00", &m) < 0);
    CHECK(params_parse_hhmm("12:60", &m) < 0);
    CHECK(params_parse_hhmm("7:00", &m) < 0);
    CHECK(params_parse_hhmm("ab:cd", &m) < 0);
    CHECK(params_parse_hhmm("12-30", &m) < 0);
    CHECK(params_parse_hhmm(NULL, &m) < 0);
    PASS("params: HH:MM parsing and range checks"); return 0;
}

static int t_ranges(void) {
    aerator_params_t a;
    CHECK(params_parse_ranges("06:00-18:00,22:00-05:00", &a) == 0 && a.range_count == 2);
    CHECK(a.ranges[1].start_min == 22 * 60 && a.ranges[1].end_min == 5 * 60);   /* qua nua dem */
    CHECK(params_parse_ranges("", &a) == 0 && a.range_count == 0);            /* rong = khong lich */
    CHECK(params_parse_ranges("06:00-06:00", &a) < 0);                        /* start == end */
    CHECK(params_parse_ranges("06:00", &a) < 0);                              /* thieu end */
    CHECK(params_parse_ranges("06:00-07:00,", &a) < 0);                       /* phan tu rong */
    CHECK(params_parse_ranges("06:00-07:00,08:00-09:00,10:00-11:00,12:00-13:00,"
                              "14:00-15:00,16:00-17:00,18:00-19:00,20:00-21:00,22:00-23:00", &a) < 0);
    PASS("params: aerator ranges (overnight, empty, invalid, max count)"); return 0;
}

static int t_times(void) {
    feeder_params_t f;
    CHECK(params_parse_times("08:00,18:30", &f) == 0 && f.time_count == 2 && f.times[1] == 18 * 60 + 30);
    CHECK(params_parse_times("", &f) == 0 && f.time_count == 0);
    CHECK(params_parse_times("08:00,", &f) < 0);
    CHECK(params_parse_times("25:00", &f) < 0);
    PASS("params: feeder times"); return 0;
}

static int t_number(void) {
    double v;
    CHECK(params_parse_number("2.5", 0, 10, &v) == 0 && v == 2.5);
    CHECK(params_parse_number("1e3", 0, 1000, &v) == 0);
    CHECK(params_parse_number("1001", 0, 1000, &v) < 0);
    CHECK(params_parse_number("abc", 0, 1000, &v) < 0);
    CHECK(params_parse_number("nan", 0, 1000, &v) < 0);
    CHECK(params_parse_number("2.5x", 0, 10, &v) < 0);
    CHECK(params_parse_number("", 0, 10, &v) < 0);
    PASS("params: numbers with range, reject nan/garbage"); return 0;
}

int main(void) {
    int (*tests[])(void) = { t_hhmm, t_ranges, t_times, t_number };
    total = (int)(sizeof tests / sizeof tests[0]);
    for (int i = 0; i < total; i++) if (tests[i]()) return 1;
    printf("%d/%d tests passed\n", passed, total);
    return 0;
}
