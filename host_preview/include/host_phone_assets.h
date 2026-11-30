#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Host preview: gzipped phone_setup.html and cities.json loaded from the tree. */
const char *host_phone_setup_gz(size_t *length);
const char *host_cities_gz(size_t *length);

#ifdef __cplusplus
}
#endif
