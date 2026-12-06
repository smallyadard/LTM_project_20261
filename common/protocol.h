#ifndef PROTOCOL_H
#define PROTOCOL_H

/* ===== Quet thiet bi (UDP) ===== */
#define SCAN_PORT          9000      /* cong UDP thiet bi lang nghe lenh quet */

#define CMD_SCAN           "SCAN"    /* controller -> thiet bi (UDP) */
#define CMD_DEVICE         "DEVICE"  /* thiet bi -> controller: DEVICE|type|id|tcp_port */

/* ===== Dieu khien (TCP, moi dong la 1 ban tin "CMD|arg|...") =====
 * Tra loi thanh cong: OK hoac OK|...    Tra loi loi: ERR|ma_loi
 *
 * CONNECT|app_id|password                 -> OK|type|id|state|token
 * PASSWD|app_id|token|old|new             -> OK
 * POWER|app_id|token|ON|OFF               -> OK|ON|OFF   (pump, aerator, feeder, ph)
 * RUN|app_id|token|ON|OFF                 -> OK|ON|OFF   (aerator: chay truc tiep)
 * FEED|app_id|token                       -> OK|kg       (feeder: cho an truc tiep)
 * SETPUMP|app_id|token|V|T                -> OK          (pump)
 * SETAERATOR|app_id|token|C|HH:MM-HH:MM,..-> OK          (aerator, "" = khong lich)
 * SETPH|app_id|token|Wca|pHmin            -> OK          (ph)
 * SETFEEDER|app_id|token|Wf|HH:MM,..      -> OK          (feeder)
 * INFO|app_id|token                      -> OK|KEY=VAL|...  (trang thai + thong so + gia tri do)
 *
 * Moi lenh dieu khien (tru CONNECT) phai co app_id va token dung cua app do. */
#define CMD_CONNECT        "CONNECT"
#define CMD_PASSWD         "PASSWD"
#define CMD_POWER          "POWER"
#define CMD_RUN            "RUN"
#define CMD_FEED           "FEED"
#define CMD_SETPUMP        "SETPUMP"
#define CMD_SETAERATOR     "SETAERATOR"
#define CMD_SETPH          "SETPH"
#define CMD_SETFEEDER      "SETFEEDER"
#define CMD_INFO           "INFO"

#define CMD_OK             "OK"
#define CMD_ERR            "ERR"     /* ERR|code */

#define ON_STR             "ON"
#define OFF_STR            "OFF"

/* ===== Ma loi ===== */
#define ERR_BUSY           "BUSY"
#define ERR_UNKNOWN_CMD    "UNKNOWN_CMD"
#define ERR_LINE_TOO_LONG  "LINE_TOO_LONG"
#define ERR_BAD_ARGS       "BAD_ARGS"
#define ERR_AUTH_FAILED    "AUTH_FAILED"     /* sai mat khau (CONNECT / PASSWD) */
#define ERR_AUTH_REQUIRED  "AUTH_REQUIRED"   /* thieu hoac sai token */
#define ERR_NOT_SUPPORTED  "NOT_SUPPORTED"   /* lenh khong ap dung cho loai thiet bi nay */
#define ERR_APPS_FULL      "APPS_FULL"       /* thiet bi da du so ung dung dang ket noi */

#endif
