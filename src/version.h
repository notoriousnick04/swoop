#ifndef SWOOP_VERSION_H
#define SWOOP_VERSION_H

/* Returns 1 if a > b, -1 if a < b, 0 if equal, -2 on a parse error. */
int version_compare(const char *a, const char *b);

#endif
