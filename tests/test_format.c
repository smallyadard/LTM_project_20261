#include <stdio.h>
#include <string.h>
#include "common/params.h"

static int passed = 0, total = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)
#define PASS(name) do { printf("  ok  %s\n", name); passed++; } while (0)

static int t_format_roundtrip(void) {
    char buf[64];
    aerator_params_t a; feeder_params_t f;
    CHECK(params_parse_ranges("06:00-07:00,22:00-05:00", &a) == 0);
    CHECK(params_format_ranges(&a, buf, sizeof buf) == 0 && strcmp(buf, "06:00-07:00,22:00-05:00") == 0);
    CHECK(params_parse_ranges("", &a) == 0 && params_format_ranges(&a, buf, sizeof buf) == 0 && buf[0] == '\0');

    CHECK(params_parse_times("08:00,17:05", &f) == 0);
    CHECK(params_format_times(&f, buf, sizeof buf) == 0 && strcmp(buf, "08:00,17:05") == 0);

    CHECK(params_format_hhmm(0, buf, 6) == 0 && strcmp(buf, "00:00") == 0);
    CHECK(params_format_hhmm(1439, buf, 6) == 0 && strcmp(buf, "23:59") == 0);
    CHECK(params_format_hhmm(1440, buf, 6) < 0);
    PASS("format: schedules format back to the same text they were parsed from"); return 0;
}

static int t_format_small_buffer(void) {
    char buf[8];
    aerator_params_t a;
    CHECK(params_parse_ranges("06:00-07:00,22:00-05:00", &a) == 0);
    CHECK(params_format_ranges(&a, buf, sizeof buf) < 0);   /* khong du cho: bao loi, khong tran bo nho */
    PASS("format: small buffer is rejected"); return 0;
}

int main(void) {
    int (*tests[])(void) = { t_format_roundtrip, t_format_small_buffer };
    total = (int)(sizeof tests / sizeof tests[0]);
    for (int i = 0; i < total; i++) if (tests[i]()) return 1;
    printf("%d/%d tests passed\n", passed, total);
    return 0;
}
