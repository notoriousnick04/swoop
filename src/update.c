#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "bgft.h"
#include "config.h"
#include "log.h"
#include "net.h"
#include "update.h"
#include "version.h"

#define STATE_FILE DATA_DIR "/update.state"
#define PKG_DIR "/data/pkg"
#define URL_MAX 512

static void trim(char *s)
{
    size_t len;
    char *start = s;

    while (*start && isspace((unsigned char)*start))
        start++;
    if (start != s)
        memmove(s, start, strlen(start) + 1);

    len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1]))
        s[--len] = '\0';
}

static void latest_urls(char *version_url, size_t version_cap,
                        char *pkg_url, size_t pkg_cap)
{
    snprintf(version_url, version_cap,
             "https://github.com/%s/%s/releases/latest/download/%s",
             GITHUB_OWNER, GITHUB_REPO, UPDATE_ASSET_VERSION);
    snprintf(pkg_url, pkg_cap,
             "https://github.com/%s/%s/releases/latest/download/%s",
             GITHUB_OWNER, GITHUB_REPO, UPDATE_ASSET_PKG);
}

void update_state_init(UpdateState *st)
{
    memset(st, 0, sizeof(*st));
    st->status = UPDATE_IDLE;
}

int update_check(UpdateState *st)
{
    char version_url[URL_MAX];
    char pkg_url[URL_MAX];
    char latest[64];
    size_t len = 0;
    int cmp;

    st->error_code = 0;
    st->latest_version[0] = '\0';
    st->pkg_url[0] = '\0';
    st->pkg_size = 0;
    st->status = UPDATE_CHECKING;

    if (net_init() != 0) {
        st->status = UPDATE_ERROR;
        st->error_code = -1;
        return -1;
    }

    latest_urls(version_url, sizeof(version_url), pkg_url, sizeof(pkg_url));

    log_printf("update: checking %s\n", version_url);

    if (http_get_text(version_url, latest, sizeof(latest), &len) != 0 ||
        len == 0) {
        st->status = UPDATE_ERROR;
        st->error_code = -2;
        return -1;
    }

    trim(latest);
    cmp = version_compare(latest, APP_VERSION);

    if (cmp == -2) {
        /* Malformed version.txt: never offer an update from it. */
        st->status = UPDATE_ERROR;
        st->error_code = -3;
        return -1;
    }
    if (cmp <= 0) {
        st->status = UPDATE_UP_TO_DATE;
        return 0;
    }

    snprintf(st->latest_version, sizeof(st->latest_version), "%s", latest);

    if (http_probe(pkg_url, st->pkg_url, sizeof(st->pkg_url),
                   &st->pkg_size) != 0) {
        st->status = UPDATE_ERROR;
        st->error_code = -4;
        return -1;
    }

    st->status = UPDATE_AVAILABLE;
    return 0;
}

int update_install(UpdateState *st)
{
    char path[64];
    int ret;

    st->status = UPDATE_REGISTERING;

    log_printf("update: registering %s\n", st->pkg_url);
    ret = bgft_register(st->pkg_url, st->pkg_size);
    if (ret >= 0) {
        log_printf("update: bgft task started\n");
        st->status = UPDATE_REGISTERED;
        return 0;
    }

    log_printf("update: bgft failed 0x%08X, staging the pkg instead\n", ret);

    mkdir(PKG_DIR, 0777);
    snprintf(path, sizeof(path), "%s/%s", PKG_DIR, UPDATE_ASSET_PKG);

    if (http_download_file(st->pkg_url, path) != 0) {
        log_printf("update: download failed\n");
        st->status = UPDATE_ERROR;
        st->error_code = -5;
        return -1;
    }

    log_printf("update: pkg ready at %s\n", path);
    st->status = UPDATE_READY;
    return 0;
}

const char *update_status_text(const UpdateState *st){
    static char buf[160];

    switch (st->status) {
    case UPDATE_IDLE:
        return "Press X to check for updates";
    case UPDATE_CHECKING:
        return "Checking...";
    case UPDATE_UP_TO_DATE:
        return "Up to date";
    case UPDATE_AVAILABLE:
        snprintf(buf, sizeof(buf), "Update available: %s (press X)",
                 st->latest_version);
        return buf;
    case UPDATE_REGISTERING:
        return "Registering update...";
    case UPDATE_REGISTERED:
        return "Update started. Swoop will close.";
    case UPDATE_READY:
        return "Ready: install it from Package Installer (Hdd)";
    case UPDATE_ERROR:
        snprintf(buf, sizeof(buf), "Error 0x%08X", st->error_code);
        return buf;
    }
    return "";
}

int update_state_save(const char *target_version)
{
    FILE *f;

    mkdir(DATA_DIR, 0777);
    f = fopen(STATE_FILE, "w");
    if (!f)
        return -1;
    fprintf(f, "pending %s\n", target_version);
    fclose(f);
    return 0;
}

int update_state_load(char *target_version, size_t cap)
{
    FILE *f;
    char line[64];
    char version[32];

    f = fopen(STATE_FILE, "r");
    if (!f)
        return 0;

    if (!fgets(line, sizeof(line), f) ||
        sscanf(line, "pending %31s", version) != 1) {
        fclose(f);
        update_state_clear();
        return 0;
    }
    fclose(f);

    snprintf(target_version, cap, "%s", version);
    return 1;
}

void update_state_clear(void)
{
    remove(STATE_FILE);
}
