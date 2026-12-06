#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "common/message.h"
#include "common/protocol.h"
#include "controller/device_client.h"
#include "device/handler.h"
#include "device/runtime.h"
#include "device/server.h"

static int passed = 0, total = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); return 1; } } while (0)
#define PASS(name) do { printf("  ok  %s\n", name); passed++; } while (0)

/* Thiet bi gia lap chay trong tien trinh con, dung dung handler/server that */
static device_rt_t child_rt;

static int child_cb(server_t *s, int idx, const char *line, void *u) {
    (void)u;
    char rep[LINE_MAX_LEN + 1];
    handler_process(&child_rt, line, rep, sizeof rep);
    server_send(s, idx, rep);
    return 0;
}

static void child_serve(int wfd) {
    device_t dev;
    device_init(&dev, DEV_PUMP, "PUMP-TEST01", "123456");
    device_rt_init(&child_rt, &dev, 1.0, 1);

    server_t srv;
    if (server_open(&srv, 0) < 0) _exit(1);
    int port = srv.port;
    if (write(wfd, &port, sizeof port) != (ssize_t)sizeof port) _exit(1);
    close(wfd);
    for (int i = 0; i < 1000; i++) server_run_once(&srv, 50, child_cb, NULL);   /* bi kill khi test xong */
    _exit(0);
}

static int t_client_flow(void) {
    int p[2];
    CHECK(pipe(p) == 0);
    pid_t pid = fork();
    CHECK(pid >= 0);
    if (pid == 0) { close(p[0]); child_serve(p[1]); }
    close(p[1]);

    int port = 0;
    CHECK(read(p[0], &port, sizeof port) == (ssize_t)sizeof port);
    close(p[0]);

    tank_device_t d;
    memset(&d, 0, sizeof d);
    snprintf(d.id, sizeof d.id, "%s", "PUMP-TEST01");
    d.type = DEV_PUMP;
    snprintf(d.ip, sizeof d.ip, "%s", "127.0.0.1");
    d.port = port;

    CHECK(dc_connect(&d, "appX", "sai") == DC_ERR_REMOTE);
    CHECK(d.token[0] == '\0');
    CHECK(dc_connect(&d, "appX", "123456") == DC_OK && strlen(d.token) == TOKEN_LEN - 1);

    message_t r;
    const char *on[1] = { "ON" };
    CHECK(dc_send(&d, "appX", CMD_POWER, 1, on, &r) == DC_OK && strcmp(r.args[0], "ON") == 0);

    const char *bad[2] = { "x", "y" };
    CHECK(dc_send(&d, "appX", CMD_SETPUMP, 2, bad, &r) == DC_ERR_REMOTE);
    CHECK(strcmp(r.args[0], ERR_BAD_ARGS) == 0 && strstr(dc_error_text(&r), "khong hop le") != NULL);

    const char *ok[2] = { "5", "2" };
    CHECK(dc_send(&d, "appX", CMD_SETPUMP, 2, ok, &r) == DC_OK);

    CHECK(dc_send(&d, "appX", CMD_INFO, 0, NULL, &r) == DC_OK);
    CHECK(strcmp(r.cmd, CMD_OK) == 0 && r.argc > 0 && strncmp(r.args[0], "STATE=", 6) == 0);

    tank_device_t no_token = d;
    no_token.token[0] = '\0';
    CHECK(dc_send(&no_token, "appX", CMD_POWER, 1, on, &r) == DC_ERR_NOTCONN);

    tank_device_t stale = d;                       /* token gia: thiet bi tu choi */
    snprintf(stale.token, sizeof stale.token, "%s", "0123456789ABCDEF0123456789ABCDEF");
    CHECK(dc_send(&stale, "appX", CMD_POWER, 1, on, &r) == DC_ERR_REMOTE);
    CHECK(strcmp(r.args[0], ERR_AUTH_REQUIRED) == 0);

    tank_device_t wrong_type = d;                  /* khai bao PH nhung thiet bi la PUMP */
    wrong_type.type = DEV_PH;
    CHECK(dc_connect(&wrong_type, "appY", "123456") == DC_ERR_PROTO);

    tank_device_t dead = d;                        /* cong khong ai lang nghe */
    dead.port = 1;
    CHECK(dc_connect(&dead, "appX", "123456") == DC_ERR_NET);

    kill(pid, SIGKILL);
    waitpid(pid, NULL, 0);
    PASS("client: connect, send with token, errors (remote/notconn/proto/net)"); return 0;
}

int main(void) {
    int (*tests[])(void) = { t_client_flow };
    total = (int)(sizeof tests / sizeof tests[0]);
    for (int i = 0; i < total; i++) if (tests[i]()) return 1;
    printf("%d/%d tests passed\n", passed, total);
    return 0;
}
