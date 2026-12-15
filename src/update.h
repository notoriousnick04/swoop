#ifndef SWOOP_UPDATE_H
#define SWOOP_UPDATE_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    UPDATE_IDLE,
    UPDATE_CHECKING,
    UPDATE_UP_TO_DATE,
    UPDATE_AVAILABLE,
    UPDATE_REGISTERING,
    UPDATE_REGISTERED,
    UPDATE_READY,
    UPDATE_ERROR
} UpdateStatus;

typedef struct {
    UpdateStatus status;
    char latest_version[32];
    char pkg_url[1024];
    uint64_t pkg_size;
    int error_code;
} UpdateState;

void update_state_init(UpdateState *st);

/* Checks the latest GitHub release against APP_VERSION. 0 on success,
 * negative on failure (st->status and st->error_code describe it). */
int update_check(UpdateState *st);

/* Downloads the release PKG to /data/pkg and asks the app installer to
 * install it. 0 on success. */
int update_install(UpdateState *st);

/* One-line description of the current status for the settings screen. */
const char *update_status_text(const UpdateState *st);

/* Pending-update marker in /data/swoop/update.state. */
int update_state_save(const char *target_version);
int update_state_load(char *target_version, size_t cap); /* 1 = pending */
void update_state_clear(void);

#endif
