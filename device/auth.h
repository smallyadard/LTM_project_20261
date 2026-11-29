#ifndef DEVICE_AUTH_H
#define DEVICE_AUTH_H
#include "common/types.h"

#define MAX_APPS 8   /* so ung dung co the giu token dong thoi tren 1 thiet bi */

typedef struct {
    char app[APP_ID_LEN];
    char token[TOKEN_LEN];
} auth_entry_t;

typedef struct {
    auth_entry_t entries[MAX_APPS];
    int          count;
} auth_table_t;

void auth_init(auth_table_t *t);

/* Cap token ngau nhien moi cho app_id (ghi de token cu neu app da ket noi truoc do).
 * Ghi token vao token_out (TOKEN_LEN byte). 0: ok, -1: bang day hoac tham so sai. */
int auth_issue(auth_table_t *t, const char *app_id, char *token_out);

/* 1: token dung voi app_id, 0: sai hoac chua ket noi. */
int auth_check(const auth_table_t *t, const char *app_id, const char *token);

#endif
