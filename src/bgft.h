#ifndef SWOOP_BGFT_H
#define SWOOP_BGFT_H

#include <stdint.h>

int bgft_init(void);
void bgft_shutdown(void);

/* Registers a download+install task for content_url. Returns the BGFT
 * task id on success, negative on failure. */
int bgft_register(const char *content_url, uint64_t pkg_size);

#endif
