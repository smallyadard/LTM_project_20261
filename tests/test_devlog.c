#include <stdio.h>
#include <string.h>
#include "device/devlog.h"

static int passed = 0, total = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)
#define PASS(name) do { printf("  ok  %s\n", name); passed++; } while (0)

#define DIR "build/test_devlog_dir"
#define FILE_PATH DIR "/DEV-LOG01.log"

static int count_lines(const char *path, char lines[][256], int max) {
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    int n = 0;
    while (n < max && fgets(lines[n], 256, f)) n++;
    fclose(f);
    return n;
}

static int t_write_and_append(void) {
    remove(FILE_PATH);
    devlog_t l;
    CHECK(devlog_open(&l, DIR, "DEV-LOG01") == 0);
    devlog_write(&l, "KHOI DONG");
    devlog_write(&l, "LENH POWER app=a -> OK");
    devlog_close(&l);

    CHECK(devlog_open(&l, DIR, "DEV-LOG01") == 0);     /* mo lai: ghi noi tiep, khong ghi de */
    devlog_write(&l, "tiep tuc");
    devlog_close(&l);

    char lines[8][256];
    CHECK(count_lines(FILE_PATH, lines, 8) == 3);
    /* moi dong: YYYY-MM-DD HH:MM:SS <noi dung> */
    CHECK(lines[0][4] == '-' && lines[0][7] == '-' && lines[0][10] == ' ' && lines[0][13] == ':');
    CHECK(strstr(lines[0], "KHOI DONG") != NULL);
    CHECK(strstr(lines[1], "LENH POWER app=a -> OK") != NULL);
    CHECK(strstr(lines[2], "tiep tuc") != NULL);
    PASS("devlog: timestamped lines, appended across reopen"); return 0;
}

static int t_no_newline_injection(void) {
    remove(FILE_PATH);
    devlog_t l;
    CHECK(devlog_open(&l, DIR, "DEV-LOG01") == 0);
    devlog_write(&l, "a\nb\rc");
    devlog_close(&l);
    char lines[4][256];
    CHECK(count_lines(FILE_PATH, lines, 4) == 1);          /* xuong dong trong msg khong tao dong moi */
    CHECK(strstr(lines[0], "a b c") != NULL);
    PASS("devlog: newlines in a message cannot forge extra log lines"); return 0;
}

static int t_sink_and_null_safe(void) {
    remove(FILE_PATH);
    devlog_t l;
    CHECK(devlog_open(&l, DIR, "DEV-LOG01") == 0);
    devlog_sink(&l, "qua sink");
    devlog_close(&l);
    devlog_write(&l, "khong crash");                       /* da dong: bo qua, khong loi */
    char lines[4][256];
    CHECK(count_lines(FILE_PATH, lines, 4) == 1 && strstr(lines[0], "qua sink") != NULL);
    PASS("devlog: sink works, closed log ignores writes"); return 0;
}

int main(void) {
    int (*tests[])(void) = { t_write_and_append, t_no_newline_injection, t_sink_and_null_safe };
    total = (int)(sizeof tests / sizeof tests[0]);
    for (int i = 0; i < total; i++) if (tests[i]()) return 1;
    printf("%d/%d tests passed\n", passed, total);
    return 0;
}
