#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common/params.h"
#include "common/protocol.h"
#include "common/randutil.h"
#include "controller/device_client.h"
#include "controller/scan.h"
#include "controller/tank_mgr.h"
#include "controller/tank_store.h"

static tank_mgr_t mgr;
#define TANK_FILE "data/tanks.dat"
#define PASS_MAX  31            /* khop PASSWORD_LEN - 1 ben thiet bi */

/* ===== [commit 10] luu/doc file (giu nguyen tu tuan 2) ===== */
static void save_or_warn(void) {
    if (tm_save(&mgr, TANK_FILE) != TM_OK) printf("Canh bao: khong luu duoc %s\n", TANK_FILE);
}

/* Doc 1 dong tu ban phim (bo '\n'). 0: ok, -1: het du lieu (EOF). */
static int ask(const char *prompt, char *buf, size_t size) {
    printf("%s", prompt);
    fflush(stdout);
    if (!fgets(buf, (int)size, stdin)) return -1;
    size_t n = strlen(buf);
    if (n > 0 && buf[n - 1] == '\n') buf[n - 1] = '\0';
    else { int c; while ((c = getchar()) != '\n' && c != EOF) {} }   /* bo phan du neu nhap qua dai */
    return 0;
}

static int ask_int(const char *prompt, int *out) {
    char buf[32], *end;
    if (ask(prompt, buf, sizeof buf) < 0) return -1;
    long v = strtol(buf, &end, 10);
    if (buf[0] == '\0' || *end != '\0') { *out = -1; return 0; }
    *out = (int)v;
    return 0;
}

static const char *err_text(int rc) {
    switch (rc) {
    case TM_ERR_ARG:   return "Ten khong hop le (1-31 ky tu, khong chua '|').";
    case TM_ERR_DUP:   return "Ten ho da ton tai.";
    case TM_ERR_FULL:  return "Da dat so ho toi da.";
    case TM_ERR_NOENT: return "Khong tim thay ho nuoi.";
    default:           return "Loi khong xac dinh.";
    }
}

static void print_dc_error(int rc, const message_t *resp) {
    switch (rc) {
    case DC_ERR_NET:    printf("Khong lien lac duoc voi thiet bi (kiem tra dia chi, cong, hoac thiet bi da tat).\n"); break;
    case DC_ERR_PROTO:  printf("Thiet bi tra loi khong dung dinh dang.\n"); break;
    case DC_ERR_NOTCONN:printf("Thiet bi chua ket noi. Hay chon 'Ket noi thiet bi' truoc.\n"); break;
    case DC_ERR_REMOTE:
        if (resp) printf("%s\n", dc_error_text(resp));
        else      printf("Thiet bi tu choi yeu cau.\n");
        break;
    default: printf("Loi khong xac dinh.\n");
    }
}

/* ===== Quan ly ho ===== */
static void do_add(void) {
    char name[64]; int id;
    if (ask("Ten ho moi: ", name, sizeof name) < 0) return;
    int rc = tm_add(&mgr, name, &id);
    if (rc == TM_OK) { printf("Da them ho '%s' (ID %d).\n", name, id); save_or_warn(); }
    else printf("%s\n", err_text(rc));
}

static void do_rename(void) {
    int id; char name[64];
    if (ask_int("ID ho can doi ten: ", &id) < 0 || ask("Ten moi: ", name, sizeof name) < 0) return;
    int rc = tm_rename(&mgr, id, name);
    if (rc == TM_OK) { printf("Da doi ten.\n"); save_or_warn(); }
    else printf("%s\n", err_text(rc));
}

static void do_delete(void) {
    int id; char yn[8];
    if (ask_int("ID ho can xoa: ", &id) < 0) return;
    tank_t *t = tm_find(&mgr, id);
    if (!t) { printf("%s\n", err_text(TM_ERR_NOENT)); return; }
    printf("Xoa ho '%s' va %d thiet bi?\n", t->name, t->device_count);
    if (ask("Nhap 'y' de xac nhan: ", yn, sizeof yn) < 0 || strcmp(yn, "y") != 0) { printf("Da huy.\n"); return; }
    tm_delete(&mgr, id);
    printf("Da xoa.\n");
    save_or_warn();
}

static void print_devices(const tank_t *t) {
    if (t->device_count == 0) { printf("Ho '%s' chua co thiet bi.\n", t->name); return; }
    printf("Ho '%s':\n%-16s %-8s %-22s %s\n", t->name, "ID", "LOAI", "DIA CHI", "KET NOI");
    for (int i = 0; i < t->device_count; i++) {
        const tank_device_t *d = &t->devices[i];
        printf("%-16s %-8s %s:%-5d %s\n", d->id, device_type_to_str(d->type), d->ip, d->port,
               d->token[0] ? "da ket noi" : "chua");
    }
}

static void do_devices(void) {
    int id;
    if (ask_int("ID ho: ", &id) < 0) return;
    tank_t *t = tm_find(&mgr, id);
    if (!t) { printf("%s\n", err_text(TM_ERR_NOENT)); return; }
    print_devices(t);
}

/* Chon ho, roi chon thiet bi trong ho. Tra ve NULL neu khong hop le. */
static tank_device_t *pick_device(void) {
    int id;
    if (ask_int("ID ho: ", &id) < 0) return NULL;
    tank_t *t = tm_find(&mgr, id);
    if (!t) { printf("%s\n", err_text(TM_ERR_NOENT)); return NULL; }
    if (t->device_count == 0) { printf("Ho '%s' chua co thiet bi.\n", t->name); return NULL; }
    print_devices(t);
    char dev_id[DEVICE_ID_LEN + 8];
    if (ask("ID thiet bi: ", dev_id, sizeof dev_id) < 0) return NULL;
    tank_device_t *d = tank_find_device(t, dev_id);
    if (!d) printf("Khong tim thay thiet bi '%s' trong ho.\n", dev_id);
    return d;
}

/* ===== Quet va them thiet bi vao ho ===== */
static void do_scan_add(void) {
    scan_result_t res[SCAN_MAX_RESULTS];
    printf("Dang quet thiet bi...\n");
    int n = scan_devices(SCAN_BROADCAST_ADDR, SCAN_PORT, 1500, res, SCAN_MAX_RESULTS);
    if (n < 0) { printf("Loi khi quet.\n"); return; }
    if (n == 0) { printf("Khong tim thay thiet bi nao.\n"); return; }

    printf("%-16s %-8s %s\n", "ID", "LOAI", "DIA CHI");
    for (int i = 0; i < n; i++)
        printf("%-16s %-8s %s:%d\n", res[i].id, device_type_to_str(res[i].type), res[i].ip, res[i].port);

    char dev_id[DEVICE_ID_LEN + 8];
    if (ask("ID thiet bi can them: ", dev_id, sizeof dev_id) < 0) return;
    scan_result_t *r = NULL;
    for (int i = 0; i < n; i++) if (strcmp(res[i].id, dev_id) == 0) { r = &res[i]; break; }
    if (!r) { printf("Khong co thiet bi '%s' trong ket qua quet.\n", dev_id); return; }

    int tid;
    if (ask_int("Them vao ID ho nao: ", &tid) < 0) return;
    tank_t *t = tm_find(&mgr, tid);
    if (!t) { printf("%s\n", err_text(TM_ERR_NOENT)); return; }

    tank_device_t d;
    memset(&d, 0, sizeof d);
    memcpy(d.id, r->id, strlen(r->id) + 1);
    d.type = r->type;
    memcpy(d.ip, r->ip, strlen(r->ip) + 1);
    d.port = r->port;

    int rc = tank_add_device(t, &d);
    if (rc == TANK_OK) { printf("Da them thiet bi '%s' vao ho '%s'.\n", d.id, t->name); save_or_warn(); }
    else if (rc == TANK_ERR_DUP)  printf("Thiet bi da co trong ho nay.\n");
    else if (rc == TANK_ERR_FULL) printf("Ho da day thiet bi.\n");
    else printf("Khong them duoc thiet bi.\n");
}

/* ===== Ket noi, doi mat khau, bat/tat ===== */
static void do_connect(void) {
    tank_device_t *d = pick_device();
    if (!d) return;
    char pw[PASS_MAX + 8];
    if (ask("Mat khau thiet bi: ", pw, sizeof pw) < 0) return;
    if (pw[0] == '\0' || strlen(pw) > PASS_MAX) { printf("Mat khau khong hop le.\n"); return; }

    int rc = dc_connect(d, mgr.app_id, pw);
    if (rc == DC_OK) { printf("Da ket noi toi '%s'.\n", d->id); save_or_warn(); }
    else if (rc == DC_ERR_REMOTE) printf("Sai mat khau hoac thiet bi tu choi ket noi.\n");
    else print_dc_error(rc, NULL);
}

static void do_passwd(void) {
    tank_device_t *d = pick_device();
    if (!d) return;
    char old_pw[PASS_MAX + 8], new_pw[PASS_MAX + 8];
    if (ask("Mat khau hien tai: ", old_pw, sizeof old_pw) < 0) return;
    if (ask("Mat khau moi: ", new_pw, sizeof new_pw) < 0) return;
    if (new_pw[0] == '\0' || strlen(new_pw) > PASS_MAX || strchr(new_pw, '|')) {
        printf("Mat khau moi khong hop le (1-31 ky tu, khong chua '|').\n");
        return;
    }
    const char *args[2] = { old_pw, new_pw };
    message_t resp;
    int rc = dc_send(d, mgr.app_id, CMD_PASSWD, 2, args, &resp);
    if (rc == DC_OK) printf("Da doi mat khau thiet bi.\n");
    else print_dc_error(rc, &resp);
}

static int ask_on_off(const char *prompt, const char **out) {
    char buf[8];
    if (ask(prompt, buf, sizeof buf) < 0) return -1;
    if (strcmp(buf, "on") == 0 || strcmp(buf, "ON") == 0)   { *out = ON_STR;  return 0; }
    if (strcmp(buf, "off") == 0 || strcmp(buf, "OFF") == 0) { *out = OFF_STR; return 0; }
    return -2;
}

static void do_power(void) {
    tank_device_t *d = pick_device();
    if (!d) return;
    if (d->type == DEV_SENSOR) { printf("Cam bien khong co bat/tat.\n"); return; }
    const char *st;
    int r = ask_on_off("Bat (on) hay tat (off): ", &st);
    if (r == -1) return;
    if (r == -2) { printf("Nhap 'on' hoac 'off'.\n"); return; }

    const char *args[1] = { st };
    message_t resp;
    int rc = dc_send(d, mgr.app_id, CMD_POWER, 1, args, &resp);
    if (rc == DC_OK) printf("Trang thai '%s': %s\n", d->id, resp.argc > 0 ? resp.args[0] : st);
    else print_dc_error(rc, &resp);
}

/* ===== Thiet lap thong so (theo loai thiet bi) ===== */
static void do_params(void) {
    tank_device_t *d = pick_device();
    if (!d) return;

    char a1[64], a2[256];
    double v;
    const char *args[2];
    message_t resp;
    int rc;

    switch (d->type) {
    case DEV_PUMP:
        if (ask("Luu luong V (m3/gio, 0.01-1000): ", a1, sizeof a1) < 0) return;
        if (params_parse_number(a1, 0.01, 1000.0, &v) < 0) { printf("V khong hop le.\n"); return; }
        if (ask("Thoi gian bom T (gio, 0.01-24): ", a2, sizeof a2) < 0) return;
        if (params_parse_number(a2, 0.01, 24.0, &v) < 0) { printf("T khong hop le.\n"); return; }
        args[0] = a1; args[1] = a2;
        rc = dc_send(d, mgr.app_id, CMD_SETPUMP, 2, args, &resp);
        break;

    case DEV_AERATOR: {
        aerator_params_t tmp;
        if (ask("Toc do quay C (vong/phut, 1-3000): ", a1, sizeof a1) < 0) return;
        if (params_parse_number(a1, 1, 3000, &v) < 0 || v != (double)(long)v) { printf("C khong hop le.\n"); return; }
        printf("Khoang gio chay, dang HH:MM-HH:MM,HH:MM-HH:MM (de trong = khong lich):\n");
        if (ask("Lich: ", a2, sizeof a2) < 0) return;
        if (params_parse_ranges(a2, &tmp) < 0) { printf("Lich khong hop le.\n"); return; }
        args[0] = a1; args[1] = a2;
        rc = dc_send(d, mgr.app_id, CMD_SETAERATOR, 2, args, &resp);
        break;
    }

    case DEV_PH:
        if (ask("Luong voi moi lan Wca (kg, 0.01-1000): ", a1, sizeof a1) < 0) return;
        if (params_parse_number(a1, 0.01, 1000.0, &v) < 0) { printf("Wca khong hop le.\n"); return; }
        if (ask("Nguong pH toi thieu pHmin (4-10): ", a2, sizeof a2) < 0) return;
        if (params_parse_number(a2, 4.0, 10.0, &v) < 0) { printf("pHmin khong hop le.\n"); return; }
        args[0] = a1; args[1] = a2;
        rc = dc_send(d, mgr.app_id, CMD_SETPH, 2, args, &resp);
        break;

    case DEV_FEEDER:
        if (ask("Luong thuc an Wf moi lan (kg, 0.01-1000): ", a1, sizeof a1) < 0) return;
        if (params_parse_number(a1, 0.01, 1000.0, &v) < 0) { printf("Wf khong hop le.\n"); return; }
        printf("Thoi diem cho an, dang HH:MM,HH:MM (de trong = khong lich):\n");
        if (ask("Lich: ", a2, sizeof a2) < 0) return;
        {
            feeder_params_t tmp;
            if (params_parse_times(a2, &tmp) < 0) { printf("Lich khong hop le.\n"); return; }
        }
        args[0] = a1; args[1] = a2;
        rc = dc_send(d, mgr.app_id, CMD_SETFEEDER, 2, args, &resp);
        break;

    default:
        printf("Cam bien khong co thong so de thiet lap.\n");
        return;
    }

    if (rc == DC_OK) { printf("Da cap nhat thong so '%s'.\n", d->id); }
    else print_dc_error(rc, &resp);
}

/* ===== Dieu khien truc tiep (quat, cho an); bom dung menu bat/tat ===== */
static void do_direct(void) {
    tank_device_t *d = pick_device();
    if (!d) return;
    message_t resp;
    int rc;

    if (d->type == DEV_AERATOR) {
        const char *st;
        int r = ask_on_off("Chay quat truc tiep (on) hay dung (off): ", &st);
        if (r == -1) return;
        if (r == -2) { printf("Nhap 'on' hoac 'off'.\n"); return; }
        const char *args[1] = { st };
        rc = dc_send(d, mgr.app_id, CMD_RUN, 1, args, &resp);
        if (rc == DC_OK) printf("Quat truc tiep: %s (lich van giu nguyen).\n", resp.args[0]);
        else print_dc_error(rc, &resp);
    } else if (d->type == DEV_FEEDER) {
        rc = dc_send(d, mgr.app_id, CMD_FEED, 0, NULL, &resp);
        if (rc == DC_OK) printf("Da cho an %s kg. Lich cho an van giu nguyen.\n", resp.argc > 0 ? resp.args[0] : "?");
        else print_dc_error(rc, &resp);
    } else {
        printf("Thiet bi nay khong co dieu khien truc tiep (dung 'Bat/tat thiet bi' cho bom).\n");
    }
}

/* ===== Xem thong tin / thong so thiet bi ===== */
typedef struct { const char *key; const char *label; } info_label_t;

static const info_label_t INFO_LABELS[] = {
    { "STATE",   "Trang thai" },
    { "SAL",     "Nong do muoi (ppt)" },
    { "O2",      "Oxi hoa tan (mg/L)" },
    { "PH",      "Do pH" },
    { "V",       "Luu luong V (m3/h)" },
    { "T",       "Thoi gian bom T (h)" },
    { "RUN_H",   "Da bom trong lan nay (h)" },
    { "VOL",     "Tong the tich da bom (m3)" },
    { "RUN",     "Dang chay" },
    { "MANUAL",  "Chay truc tiep" },
    { "RPM",     "Toc do quay C (vong/phut)" },
    { "SCHED",   "Lich chay quat" },
    { "WCA",     "Luong voi moi lan Wca (kg)" },
    { "PHMIN",   "Nguong pH toi thieu" },
    { "DOSES",   "So lan phun voi" },
    { "LIME_KG", "Tong voi da phun (kg)" },
    { "WF",      "Luong thuc an Wf (kg)" },
    { "TIMES",   "Lich cho an" },
    { "FED_N",   "So lan cho an" },
    { "FED_KG",  "Tong thuc an da cho (kg)" },
};

static const char *info_label(const char *key) {
    for (size_t i = 0; i < sizeof INFO_LABELS / sizeof INFO_LABELS[0]; i++)
        if (strcmp(INFO_LABELS[i].key, key) == 0) return INFO_LABELS[i].label;
    return key;
}

static void print_info(const tank_device_t *d, const message_t *r) {
    printf("Thong tin '%s' (%s):\n", d->id, device_type_to_str(d->type));
    for (int i = 0; i < r->argc; i++) {
        char key[32];
        const char *eq = strchr(r->args[i], '=');
        if (!eq) continue;
        size_t kl = (size_t)(eq - r->args[i]);
        if (kl >= sizeof key) continue;
        memcpy(key, r->args[i], kl);
        key[kl] = '\0';
        const char *val = eq + 1;

        if (strcmp(key, "RUN") == 0 || strcmp(key, "MANUAL") == 0) val = (val[0] == '1') ? "co" : "khong";
        else if (strcmp(key, "SCHED") == 0 || strcmp(key, "TIMES") == 0)
            val = val[0] ? val : "(khong co)";

        printf("  %-28s %s\n", info_label(key), val);
    }
}

static void do_info(void) {
    tank_device_t *d = pick_device();
    if (!d) return;
    message_t resp;
    int rc = dc_send(d, mgr.app_id, CMD_INFO, 0, NULL, &resp);
    if (rc == DC_OK) print_info(d, &resp);
    else print_dc_error(rc, &resp);
}

int main(void) {
    tm_init(&mgr);
    /* [commit 10] DOC FILE: bat dau */
    int rc = tm_load(&mgr, TANK_FILE);
    if (rc == TM_ERR_FORMAT) printf("Canh bao: file %s bi hong, bat dau danh sach rong.\n", TANK_FILE);
    /* [commit 10] DOC FILE: ket thuc */

    /* ID ung dung: sinh ngau nhien 1 lan khi cai dat, luu lai de token cua thiet bi van hop le sau khi khoi dong lai */
    if (mgr.app_id[0] == '\0') {
        char id[APP_ID_LEN];
        if (rand_hex(id, APP_ID_LEN - 1) == 0) {
            memcpy(mgr.app_id, id, APP_ID_LEN);
            save_or_warn();
        }
    }

    for (;;) {
        printf("\n=== QUAN LY HO NUOI ===\n"
               "1. Danh sach ho\n2. Them ho\n3. Doi ten ho\n4. Xoa ho\n5. Xem thiet bi trong ho\n"
               "6. Quet va them thiet bi vao ho\n7. Ket noi thiet bi\n8. Doi mat khau thiet bi\n"
               "9. Bat/tat thiet bi\n10. Thiet lap thong so thiet bi\n11. Dieu khien truc tiep (quat, cho an)\n"
               "12. Xem thong tin va thong so thiet bi\n0. Thoat\n");
        int choice;
        if (ask_int("Chon: ", &choice) < 0) break;                   /* EOF */
        switch (choice) {
        case 1:  tm_print(&mgr, stdout); break;
        case 2:  do_add(); break;
        case 3:  do_rename(); break;
        case 4:  do_delete(); break;
        case 5:  do_devices(); break;
        case 6:  do_scan_add(); break;
        case 7:  do_connect(); break;
        case 8:  do_passwd(); break;
        case 9:  do_power(); break;
        case 10: do_params(); break;
        case 11: do_direct(); break;
        case 12: do_info(); break;
        case 0:  return 0;
        default: printf("Lua chon khong hop le.\n");
        }
    }
    return 0;
}
