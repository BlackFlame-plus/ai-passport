#include "apps/xiaozhi/grok_config.h"

#include <string.h>

bool grok_copy_key(char *out, size_t cap)
{
    if (out && cap) out[0] = '\0';
    return false;
}

bool grok_has_key(void) { return false; }

bool grok_set_key(const char *key)
{
    if (key == NULL) return false;
    if (key[0] == '\0') return true;
    return grok_key_acceptable(key);
}

void grok_proxy_get(char *host, size_t cap, uint16_t *port)
{
    if (host && cap) host[0] = '\0';
    if (port) *port = 0;
}

bool grok_proxy_set(const char *host, uint16_t port)
{
    return grok_proxy_acceptable(host ? host : "", port);
}
