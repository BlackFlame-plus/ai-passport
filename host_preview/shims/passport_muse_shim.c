#include "passport_muse.h"

#include <string.h>

esp_err_t passport_muse_set_sdk_token(const char *) { return ESP_OK; }
void passport_muse_config_status(bool *token_set, bool *paired)
{
    if (token_set) *token_set = false;
    if (paired) *paired = false;
}
esp_err_t passport_muse_set_proxy(const char *, uint16_t) { return ESP_OK; }
bool passport_muse_proxy_valid(const char *, uint16_t) { return false; }
void passport_muse_proxy_config(char *host, size_t cap, uint16_t *port)
{
    if (host && cap) host[0] = 0;
    if (port) *port = 0;
}
int passport_muse_proxy_route_info(char *host, size_t cap, uint16_t *port)
{
    if (host && cap) host[0] = 0;
    if (port) *port = 0;
    return 0;
}
esp_err_t passport_muse_start(void) { return ESP_OK; }
bool passport_muse_stop(void) { return true; }
void passport_muse_key(bool, bool) {}
void passport_muse_confirm(void) {}
void passport_muse_repair(void) {}
void passport_muse_log_diagnostics(void) {}
void passport_muse_snapshot(passport_muse_snapshot_t *out)
{
    if (!out) return;
    memset(out, 0, sizeof(*out));
    out->stage = PASSPORT_MUSE_NEEDS_TOKEN;
}
size_t muse_hatch_reply_page(const char *, size_t, char *out, size_t cap)
{
    if (out && cap) out[0] = 0;
    return 0;
}
bool passport_muse_diagnostic_ble_cycle(void) { return false; }
