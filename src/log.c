#include <stdarg.h>
#include <stdio.h>
#include <sys/stat.h>

#include "config.h"
#include "log.h"

static FILE *s_file;

void log_init(void)
{
    mkdir(DATA_DIR, 0777);
    s_file = fopen(DATA_DIR "/swoop.log", "a");
    if (s_file)
        setvbuf(s_file, NULL, _IONBF, 0);
    log_printf("swoop %s boot\n", APP_VERSION);
}

void log_printf(const char *fmt, ...)
{
    va_list ap;

    /* Keep the klog copy. */
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);

    if (s_file) {
        va_start(ap, fmt);
        vfprintf(s_file, fmt, ap);
        va_end(ap);
    }
}
