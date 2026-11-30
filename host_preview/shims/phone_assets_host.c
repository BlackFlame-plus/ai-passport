#include "host_phone_assets.h"

#include <stdio.h>
#include <stdlib.h>

#ifndef PASSPORT_PROJECT_ROOT
#error PASSPORT_PROJECT_ROOT must be defined
#endif

/* CMake writes phone_setup.html.gz next to this shim; cities.json.gz ships in-tree. */
#ifndef HOST_PHONE_SETUP_GZ
#define HOST_PHONE_SETUP_GZ PASSPORT_PROJECT_ROOT "/host_preview/.cache/phone_setup.html.gz"
#endif
#define CITIES_GZ PASSPORT_PROJECT_ROOT "/main/apps/home/cities.json.gz"

static unsigned char *s_phone_gz;
static size_t s_phone_gz_len;
static unsigned char *s_cities_gz;
static size_t s_cities_gz_len;
static int s_ready;

static unsigned char *load_file(const char *path, size_t *out_len)
{
    FILE *fp = fopen(path, "rb");
    if (!fp) return NULL;
    if (fseek(fp, 0, SEEK_END) != 0) {
        fclose(fp);
        return NULL;
    }
    long len = ftell(fp);
    if (len < 0) {
        fclose(fp);
        return NULL;
    }
    rewind(fp);
    unsigned char *buf = (unsigned char *)malloc((size_t)len);
    if (!buf) {
        fclose(fp);
        return NULL;
    }
    size_t got = fread(buf, 1, (size_t)len, fp);
    fclose(fp);
    if (got != (size_t)len) {
        free(buf);
        return NULL;
    }
    *out_len = (size_t)len;
    return buf;
}

static void ensure_ready(void)
{
    if (s_ready) return;
    s_ready = 1;
    s_phone_gz = load_file(HOST_PHONE_SETUP_GZ, &s_phone_gz_len);
    s_cities_gz = load_file(CITIES_GZ, &s_cities_gz_len);
}

const char *host_phone_setup_gz(size_t *length)
{
    ensure_ready();
    if (length) *length = s_phone_gz_len;
    return s_phone_gz ? (const char *)s_phone_gz : "";
}

const char *host_cities_gz(size_t *length)
{
    ensure_ready();
    if (length) *length = s_cities_gz_len;
    return s_cities_gz ? (const char *)s_cities_gz : "";
}
