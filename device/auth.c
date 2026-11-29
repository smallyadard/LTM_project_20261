#include "device/auth.h"
#include "common/randutil.h"
#include <stdio.h>
#include <string.h>

void auth_init(auth_table_t *t) {
    memset(t, 0, sizeof(*t));
}

static auth_entry_t *find_app(auth_table_t *t, const char *app_id) {
    for (int i = 0; i < t->count; i++) {
        if (strcmp(t->entries[i].app, app_id) == 0) return &t->entries[i];
    }
    return NULL;
}

int auth_issue(auth_table_t *t, const char *app_id, char *token_out) {
    if (!t || !app_id || !token_out || app_id[0] == '\0' || strlen(app_id) >= APP_ID_LEN) return -1;

    char token[TOKEN_LEN];
    if (rand_hex(token, TOKEN_LEN - 1) < 0) return -1;

    auth_entry_t *e = find_app(t, app_id);
    if (!e) {
        if (t->count >= MAX_APPS) return -1;
        e = &t->entries[t->count++];
        snprintf(e->app, sizeof e->app, "%s", app_id);
    }
    memcpy(e->token, token, TOKEN_LEN);
    memcpy(token_out, token, TOKEN_LEN);
    return 0;
}

int auth_check(const auth_table_t *t, const char *app_id, const char *token) {
    if (!t || !app_id || !token || token[0] == '\0') return 0;
    for (int i = 0; i < t->count; i++) {
        const auth_entry_t *e = &t->entries[i];
        if (strcmp(e->app, app_id) == 0 && strcmp(e->token, token) == 0) return 1;
    }
    return 0;
}
