#include "controller/device_client.h"
#include "common/linebuf.h"
#include "common/message.h"
#include "common/net.h"
#include "common/protocol.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#define DC_TIMEOUT_MS 3000

static int set_nonblock(int fd, int on) {
    int fl = fcntl(fd, F_GETFL);
    if (fl < 0) return -1;
    fl = on ? (fl | O_NONBLOCK) : (fl & ~O_NONBLOCK);
    return fcntl(fd, F_SETFL, fl);
}

/* Mot lan hoi dap: mo TCP, gui 1 dong, doc 1 dong tra loi, dong ket noi.
 * Ket noi co gioi han thoi gian (non-blocking + poll) de khong treo giao dien. */
static int dc_request(const char *ip, int port, const char *line, char *reply, size_t reply_size) {
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return DC_ERR_NET;

    struct sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((unsigned short)port);
    if (inet_pton(AF_INET, ip, &a.sin_addr) != 1) { close(fd); return DC_ERR_NET; }

    if (set_nonblock(fd, 1) < 0) { close(fd); return DC_ERR_NET; }

    int rc = connect(fd, (struct sockaddr *)&a, sizeof a);
    if (rc < 0 && errno == EINPROGRESS) {
        struct pollfd p = { .fd = fd, .events = POLLOUT };
        if (poll(&p, 1, DC_TIMEOUT_MS) == 1) {
            int err = 0; socklen_t el = sizeof err;
            getsockopt(fd, SOL_SOCKET, SO_ERROR, &err, &el);
            rc = err ? -1 : 0;
        } else {
            rc = -1;
        }
    }
    if (rc < 0) { close(fd); return DC_ERR_NET; }
    set_nonblock(fd, 0);

    int result = DC_ERR_NET;
    if (send_line(fd, line) == 0) {
        linebuf_t lb;
        lb_init(&lb);
        if (recv_line(fd, &lb, reply, reply_size, DC_TIMEOUT_MS) == 1) result = DC_OK;
    }
    close(fd);
    return result;
}

int dc_connect(tank_device_t *d, const char *app_id, const char *password) {
    if (!d || !app_id || !password) return DC_ERR_PROTO;

    const char *args[2] = { app_id, password };
    char line[LINE_MAX_LEN + 1];
    if (msg_build(line, sizeof line, CMD_CONNECT, 2, args) < 0) return DC_ERR_PROTO;

    char reply[LINE_MAX_LEN + 1];
    int rc = dc_request(d->ip, d->port, line, reply, sizeof reply);
    if (rc != DC_OK) return rc;

    message_t r;
    if (msg_parse(reply, &r) < 0) return DC_ERR_PROTO;
    if (strcmp(r.cmd, CMD_ERR) == 0) return DC_ERR_REMOTE;
    /* OK|type|id|state|token */
    if (strcmp(r.cmd, CMD_OK) != 0 || r.argc != 4) return DC_ERR_PROTO;

    device_type_t type;
    if (device_type_from_str(r.args[0], &type) < 0 || type != d->type
        || strcmp(r.args[1], d->id) != 0 || strlen(r.args[3]) != TOKEN_LEN - 1) {
        return DC_ERR_PROTO;
    }
    memcpy(d->token, r.args[3], strlen(r.args[3]) + 1);
    return DC_OK;
}

int dc_send(const tank_device_t *d, const char *app_id, const char *cmd,
            int argc, const char *const args[], message_t *resp) {
    if (!d || !app_id || !cmd || !resp || argc < 0 || argc > MSG_MAX_ARGS - 2) return DC_ERR_PROTO;
    if (d->token[0] == '\0') return DC_ERR_NOTCONN;

    const char *full[MSG_MAX_ARGS];
    full[0] = app_id;
    full[1] = d->token;
    for (int i = 0; i < argc; i++) full[2 + i] = args[i];

    char line[LINE_MAX_LEN + 1];
    if (msg_build(line, sizeof line, cmd, 2 + argc, full) < 0) return DC_ERR_PROTO;

    char reply[LINE_MAX_LEN + 1];
    int rc = dc_request(d->ip, d->port, line, reply, sizeof reply);
    if (rc != DC_OK) return rc;
    if (msg_parse(reply, resp) < 0) return DC_ERR_PROTO;
    if (strcmp(resp->cmd, CMD_OK) == 0) return DC_OK;
    if (strcmp(resp->cmd, CMD_ERR) == 0) return DC_ERR_REMOTE;
    return DC_ERR_PROTO;
}

const char *dc_error_text(const message_t *resp) {
    const char *code = resp->argc > 0 ? resp->args[0] : "";
    if (strcmp(code, ERR_AUTH_FAILED) == 0)   return "Sai mat khau.";
    if (strcmp(code, ERR_AUTH_REQUIRED) == 0) return "Chua ket noi hoac token khong hop le (hay ket noi lai).";
    if (strcmp(code, ERR_NOT_SUPPORTED) == 0) return "Thiet bi nay khong ho tro lenh nay.";
    if (strcmp(code, ERR_APPS_FULL) == 0)     return "Thiet bi da du so ung dung dang ket noi.";
    if (strcmp(code, ERR_BAD_ARGS) == 0)      return "Tham so khong hop le.";
    return "Thiet bi tra loi loi.";
}
