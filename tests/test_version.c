#include <stdio.h>

#include "version.h"

static int failures;

#define CHECK(expr) do { \
    if (!(expr)) { \
        printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #expr); \
        failures++; \
    } \
} while (0)

int main(void)
{
    CHECK(version_compare("0.1.0", "0.2.0") == -1);
    CHECK(version_compare("0.2.0", "0.1.0") == 1);
    CHECK(version_compare("0.1.0", "0.1.0") == 0);
    CHECK(version_compare("1.0", "1.0.0") == 0);
    CHECK(version_compare("0.10.0", "0.9.9") == 1);
    CHECK(version_compare("0.2.0\n", "0.1.0") == 1);
    CHECK(version_compare("garbage", "0.1.0") == -2);
    CHECK(version_compare("", "0.1.0") == -2);

    if (failures == 0)
        printf("all version tests passed\n");
    return failures ? 1 : 0;
}
