#include <stdio.h>
#include <string.h>
#include <stdbool.h>

#include <orbis/AppInstUtil.h>
#include <orbis/Sysmodule.h>

#include "installer.h"
#include "log.h"

#define SCE_APP_INSTALLER_ERROR_APP_NOT_FOUND 0x80A3000E

int installer_install_pkg(const char *pkg_path)
{
    char title_id[16];
    int32_t is_app = 0;
    int32_t slot = -1;
    int32_t ret;

    ret = sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_APP_INST_UTIL);
    log_printf("installer: load module 0x%08X\n", ret);

    ret = sceAppInstUtilInitialize();
    log_printf("installer: init 0x%08X\n", ret);
    if (ret < 0)
        return ret;

    memset(title_id, 0, sizeof(title_id));
    ret = sceAppInstUtilGetTitleIdFromPkg(pkg_path, title_id, &is_app);
    log_printf("installer: title '%s' is_app %d (0x%08X)\n", title_id, is_app, ret);
    if (ret < 0)
        return ret;

    ret = sceAppInstUtilGetPrimaryAppSlot(title_id, &slot);
    log_printf("installer: slot %d (0x%08X)\n", slot, ret);
    if (ret < 0 && ret != SCE_APP_INSTALLER_ERROR_APP_NOT_FOUND)
        return ret;

    if (is_app) {
        ret = sceAppInstUtilAppPrepareOverwritePkg(pkg_path);
        log_printf("installer: prepare overwrite 0x%08X\n", ret);
        if (ret < 0)
            return ret;
    }

    ret = sceAppInstUtilAppInstallPkg(pkg_path, 0);
    log_printf("installer: install pkg 0x%08X\n", ret);
    return ret;
}
