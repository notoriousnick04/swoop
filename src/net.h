#ifndef SWOOP_NET_H
#define SWOOP_NET_H

#include <stddef.h>
#include <stdint.h>

int net_init(void);
void net_shutdown(void);

/* GET url and copy the body into buf (NUL-terminated). 0 on success. */
int http_get_text(const char *url, char *buf, size_t cap, size_t *len);

/* GET url with Range: bytes=0-0. On success fills the final URL and the
 * total asset size. 0 on success. */
int http_probe(const char *url, char *final_url, size_t cap,
               uint64_t *content_len);

/* GET url and stream the body into path. 0 on success. */
int http_download_file(const char *url, const char *path);

#endif
