#include <ctype.h>

#include "version.h"

#define MAX_COMPONENTS 3

static int parse_version(const char *s, long out[MAX_COMPONENTS])
{
    const char *p = s;
    int count = 0;
    int i;

    while (*p && isspace((unsigned char)*p))
        p++;
    if (!*p)
        return -1;

    for (;;) {
        long value = 0;
        int digits = 0;

        if (count >= MAX_COMPONENTS)
            return -1;

        while (*p >= '0' && *p <= '9') {
            value = value * 10 + (*p - '0');
            digits++;
            p++;
        }
        if (!digits)
            return -1;

        out[count++] = value;

        if (*p == '.') {
            p++;
            continue;
        }
        break;
    }

    while (*p && isspace((unsigned char)*p))
        p++;
    if (*p)
        return -1;

    for (i = count; i < MAX_COMPONENTS; i++)
        out[i] = 0;

    return 0;
}

int version_compare(const char *a, const char *b)
{
    long va[MAX_COMPONENTS];
    long vb[MAX_COMPONENTS];
    int i;

    if (parse_version(a, va) != 0 || parse_version(b, vb) != 0)
        return -2;

    for (i = 0; i < MAX_COMPONENTS; i++) {
        if (va[i] < vb[i])
            return -1;
        if (va[i] > vb[i])
            return 1;
    }
    return 0;
}
