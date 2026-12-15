#include <stdio.h>
#include <stdbool.h>

#include <orbis/AppInstUtil.h>

#include "bgft.h"

int bgft_install_pkg(const char *pkg_path)
{
    int ret;

    ret = sceAppInstUtilInitialize();
    if (ret < 0) {
        printf("install: sceAppInstUtilInitialize failed 0x%08X\n", ret);
        return ret;
    }

    ret = sceAppInstUtilAppInstallPkg(pkg_path, NULL);
    if (ret < 0) {
        printf("install: sceAppInstUtilAppInstallPkg(%s) failed 0x%08X\n",
               pkg_path, ret);
        return ret;
    }

    printf("install: package install started for %s\n", pkg_path);
    return 0;
}
