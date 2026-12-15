#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdbool.h>

#include <orbis/Http.h>
#include <orbis/Net.h>
#include <orbis/Ssl.h>
#include <orbis/Sysmodule.h>

#include "log.h"
#include "net.h"

#define NET_POOL_SIZE (4 * 1024)
/* GitHub's certificate chain needs more than the 128 KiB SDK default. */
#define SSL_POOL_SIZE (512 * 1024)
#define HTTP_POOL_SIZE (256 * 1024)
#define HTTP_USER_AGENT "Mozilla/5.0 (PLAYSTATION 4; 1.00)"
#define MAX_REDIRECTS 5

static int s_net_mem_id;
static int s_ssl_ctx_id;
static int s_http_ctx_id;
static int s_initialized;

static int ssl_callback(int libssl_id, unsigned int verify_err,
                        void *const ssl_cert[], int cert_num, void *user_arg)
{
    (void)libssl_id;
    (void)verify_err;
    (void)ssl_cert;
    (void)cert_num;
    (void)user_arg;
    /* Accept the certificate: the console CA store is not reliable. */
    return 1;
}

int net_init(void)
{
    int ret;

    if (s_initialized)
        return 0;

    ret = sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
    if (ret < 0) {
        log_printf("net: cannot load NET module 0x%08X\n", ret);
        return -1;
    }
    ret = sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_HTTP);
    if (ret < 0) {
        log_printf("net: cannot load HTTP module 0x%08X\n", ret);
        return -1;
    }
    ret = sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SSL);
    if (ret < 0) {
        log_printf("net: cannot load SSL module 0x%08X\n", ret);
        return -1;
    }

    if (sceNetInit() < 0) {
        log_printf("net: sceNetInit failed\n");
        return -1;
    }

    s_net_mem_id = sceNetPoolCreate("swoop", NET_POOL_SIZE, 0);
    if (s_net_mem_id < 0) {
        log_printf("net: sceNetPoolCreate failed\n");
        return -1;
    }

    s_ssl_ctx_id = sceSslInit(SSL_POOL_SIZE);
    if (s_ssl_ctx_id < 0) {
        log_printf("net: sceSslInit failed\n");
        return -1;
    }

    s_http_ctx_id = sceHttpInit(s_net_mem_id, s_ssl_ctx_id, HTTP_POOL_SIZE);
    if (s_http_ctx_id < 0) {
        log_printf("net: sceHttpInit failed\n");
        return -1;
    }

    s_initialized = 1;
    return 0;
}

void net_shutdown(void)
{
    if (!s_initialized)
        return;

    sceHttpTerm(s_http_ctx_id);
    sceSslTerm(s_ssl_ctx_id);
    sceNetPoolDestroy(s_net_mem_id);
    s_initialized = 0;
}

static int request_open(const char *url, int *tpl_out, int *conn_out,
                        int *req_out)
{
    int tpl;
    int conn;
    int req;
    int ret;

    tpl = sceHttpCreateTemplate(s_http_ctx_id, HTTP_USER_AGENT,
                                ORBIS_HTTP_VERSION_1_1, 1);
    if (tpl < 0) {
        log_printf("net: sceHttpCreateTemplate failed 0x%08X\n", tpl);
        return -1;
    }

    /* GitHub's response headers overflow the default buffer
     * (SCE_HTTP_ERROR_TOO_LARGE_RESPONSE_HEADER otherwise). */
    sceHttpSetResponseHeaderMaxSize(tpl, 32 * 1024);

    ret = sceHttpsSetSslCallback(tpl, (OrbisHttpsCallback)ssl_callback, NULL);
    if (ret < 0)
        log_printf("net: sceHttpsSetSslCallback failed 0x%08X\n", ret);

    conn = sceHttpCreateConnectionWithURL(tpl, url, 1);
    if (conn < 0) {
        log_printf("net: sceHttpCreateConnectionWithURL failed 0x%08X (%s)\n",
               conn, url);
        sceHttpDeleteTemplate(tpl);
        return -1;
    }

    req = sceHttpCreateRequestWithURL(conn, ORBIS_METHOD_GET, url, 0);
    if (req < 0) {
        log_printf("net: sceHttpCreateRequestWithURL failed 0x%08X\n", req);
        sceHttpDeleteConnection(conn);
        sceHttpDeleteTemplate(tpl);
        return -1;
    }

    *tpl_out = tpl;
    *conn_out = conn;
    *req_out = req;
    return 0;
}

static void request_close(int tpl, int conn, int req)
{
    if (req >= 0)
        sceHttpDeleteRequest(req);
    if (conn >= 0)
        sceHttpDeleteConnection(conn);
    if (tpl >= 0)
        sceHttpDeleteTemplate(tpl);
}

int http_get_text(const char *url, char *buf, size_t cap, size_t *len)
{
    int tpl = -1;
    int conn = -1;
    int req = -1;
    int32_t status = 0;
    size_t total = 0;
    int ret = -1;

    if (!s_initialized || !url || !buf || cap == 0) {
        log_printf("net: get called in a bad state (%d %p %p %u)\n",
               s_initialized, (void *)url, (void *)buf, (unsigned)cap);
        return -1;
    }

    log_printf("net: get %s\n", url);

    if (request_open(url, &tpl, &conn, &req) != 0)
        return -1;

    {
        int ret = sceHttpSendRequest(req, NULL, 0);
        if (ret < 0) {
            log_printf("net: send failed for %s: 0x%08X\n", url, ret);
            goto done;
        }
    }
    if (sceHttpGetStatusCode(req, &status) < 0) {
        log_printf("net: status failed for %s\n", url);
        goto done;
    }
    if (status != 200) {
        log_printf("net: HTTP %d for %s\n", (int)status, url);
        goto done;
    }

    for (;;) {
        int read;
        if (total >= cap - 1)
            break;
        read = sceHttpReadData(req, buf + total,
                               (uint32_t)(cap - 1 - total));
        if (read < 0) {
            log_printf("net: read failed for %s\n", url);
            goto done;
        }
        if (read == 0)
            break;
        total += (size_t)read;
    }

    buf[total] = '\0';
    if (len)
        *len = total;
    ret = 0;

done:
    request_close(tpl, conn, req);
    return ret;
}

int http_download_file(const char *url, const char *path)
{
    int tpl = -1;
    int conn = -1;
    int req = -1;
    int32_t status = 0;
    FILE *out = NULL;
    static char chunk[64 * 1024];
    uint64_t total = 0;
    int ret = -1;

    if (!s_initialized || !url || !path)
        return -1;

    log_printf("net: download %s -> %s\n", url, path);

    if (request_open(url, &tpl, &conn, &req) != 0)
        return -1;

    {
        int err = sceHttpSendRequest(req, NULL, 0);
        if (err < 0) {
            log_printf("net: download send failed 0x%08X\n", err);
            goto done;
        }
    }
    if (sceHttpGetStatusCode(req, &status) < 0 || status != 200) {
        log_printf("net: download HTTP %d\n", (int)status);
        goto done;
    }

    out = fopen(path, "wb");
    if (!out) {
        log_printf("net: cannot open %s for writing\n", path);
        goto done;
    }

    for (;;) {
        int read = sceHttpReadData(req, chunk, sizeof(chunk));
        if (read < 0) {
            log_printf("net: download read failed 0x%08X after %llu bytes\n",
                       read, (unsigned long long)total);
            goto done;
        }
        if (read == 0)
            break;
        if (fwrite(chunk, 1, (size_t)read, out) != (size_t)read) {
            log_printf("net: download write failed after %llu bytes\n",
                       (unsigned long long)total);
            goto done;
        }
        total += (uint64_t)read;
        if (total % (1024 * 1024) < (uint64_t)read)
            log_printf("net: downloaded %llu bytes\n",
                       (unsigned long long)total);
    }

    log_printf("net: downloaded %llu bytes\n", (unsigned long long)total);
    ret = 0;

done:
    if (out)
        fclose(out);
    request_close(tpl, conn, req);
    return ret;
}

static const char *find_header(const char *headers, const char *name)
{
    size_t name_len = strlen(name);
    const char *line = headers;

    while (line && *line) {
        const char *end = strchr(line, '\n');
        size_t len = end ? (size_t)(end - line) : strlen(line);

        if (len > name_len && strncasecmp(line, name, name_len) == 0 &&
            line[name_len] == ':') {
            const char *value = line + name_len + 1;
            while (*value == ' ')
                value++;
            return value;
        }
        line = end ? end + 1 : NULL;
    }
    return NULL;
}

static int probe_once(const char *url, char *final_url, size_t cap,
                      uint64_t *content_len, char *next_url, size_t next_cap)
{
    int tpl = -1;
    int conn = -1;
    int req = -1;
    int32_t status = 0;
    int32_t len_result = 0;
    size_t header_size = 0;
    size_t body_len = 0;
    char *headers = NULL;
    const char *location;
    const char *content_range;
    int ret = -1;

    if (request_open(url, &tpl, &conn, &req) != 0)
        return -1;

    /* Best effort: ask for a redirect-free response so we can see Location. */
    sceHttpSetAutoRedirect(req, 0);
    sceHttpAddRequestHeader(req, "Range", "bytes=0-0", 0);

    if (sceHttpSendRequest(req, NULL, 0) < 0) {
        log_printf("net: probe send failed for %s\n", url);
        goto done;
    }
    if (sceHttpGetStatusCode(req, &status) < 0) {
        log_printf("net: probe status failed for %s\n", url);
        goto done;
    }

    if (sceHttpGetAllResponseHeaders(req, &headers, &header_size) == 0 &&
        headers) {
        location = find_header(headers, "Location");
        if ((status == 301 || status == 302 || status == 303 ||
             status == 307 || status == 308) && location) {
            size_t i = 0;
            while (location[i] && location[i] != '\r' &&
                   location[i] != '\n' && i + 1 < next_cap) {
                next_url[i] = location[i];
                i++;
            }
            next_url[i] = '\0';
            ret = 1;
            goto done;
        }

        content_range = find_header(headers, "Content-Range");
        if (content_range) {
            const char *slash = strchr(content_range, '/');
            if (slash && slash[1] >= '0' && slash[1] <= '9')
                *content_len = strtoull(slash + 1, NULL, 10);
        }
    }

    if (*content_len == 0) {
        if (sceHttpGetResponseContentLength(req, &len_result, &body_len) == 0 &&
            len_result == ORBIS_HTTP_CONTENTLEN_EXIST)
            *content_len = body_len;
    }

    if (status == 200 || status == 206) {
        size_t i = 0;
        while (url[i] && i + 1 < cap) {
            final_url[i] = url[i];
            i++;
        }
        final_url[i] = '\0';
        ret = 0;
    } else {
        log_printf("net: probe HTTP %d for %s\n", (int)status, url);
    }

done:
    request_close(tpl, conn, req);
    return ret;
}

int http_probe(const char *url, char *final_url, size_t cap,
               uint64_t *content_len)
{
    char current[1024];
    char next[1024];
    int redirects = 0;

    if (!s_initialized || !url || !final_url || !content_len)
        return -1;

    *content_len = 0;
    snprintf(current, sizeof(current), "%s", url);

    for (;;) {
        int ret = probe_once(current, final_url, cap, content_len,
                             next, sizeof(next));
        if (ret == 0)
            return 0;
        if (ret != 1)
            return -1;
        if (++redirects > MAX_REDIRECTS)
            return -1;
        snprintf(current, sizeof(current), "%s", next);
    }
}
