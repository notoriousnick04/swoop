#ifndef SWOOP_BGFT_H
#define SWOOP_BGFT_H

#include <stdint.h>

int bgft_init(void);
void bgft_shutdown(void);

/* Registers and starts a download+install task for content_url.
 * Returns 0 on success (task started), the PS4 error code otherwise. */
int bgft_register(const char *content_url, uint64_t pkg_size);

#endif
