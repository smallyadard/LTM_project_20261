#ifndef CONTROLLER_DEVICE_CLIENT_H
#define CONTROLLER_DEVICE_CLIENT_H
#include "common/message.h"
#include "common/tank.h"

#define DC_OK           0
#define DC_ERR_NET     (-1)   /* khong ket noi duoc / mat ket noi / het gio */
#define DC_ERR_PROTO   (-2)   /* tra loi sai dinh dang hoac khong khop voi thiet bi da luu */
#define DC_ERR_REMOTE  (-3)   /* thiet bi tra ERR|ma_loi (xem resp) */
#define DC_ERR_NOTCONN (-4)   /* thiet bi chua ket noi (chua co token) */

/* Ket noi toi thiet bi: gui CONNECT|app_id|password. Neu dung, luu token vao d->token.
 * Tra ve DC_OK hoac ma loi o tren. */
int dc_connect(tank_device_t *d, const char *app_id, const char *password);

/* Gui 1 lenh dieu khien: CMD|app_id|token|args... (token lay tu d->token).
 * resp nhan lenh phan hoi (cmd = OK hoac ERR, args = cac truong sau do).
 * Tra ve DC_OK neu thiet bi tra OK, DC_ERR_REMOTE neu tra ERR. */
int dc_send(const tank_device_t *d, const char *app_id, const char *cmd,
            int argc, const char *const args[], message_t *resp);

/* Cau thong bao loi tieng Viet cho ma ERR tra ve tu thiet bi. */
const char *dc_error_text(const message_t *resp);

#endif
