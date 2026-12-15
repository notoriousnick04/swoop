#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdbool.h>
#include <sys/mman.h>

#include <orbis/Bgft.h>
#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>

#include "bgft.h"
#include "config.h"
#include "log.h"

/* The recipe mirrors LightningMods' store-api, which works on sandboxed apps. */
#define BGFT_HEAP_SIZE (1024 * 1024)
#define BGFT_ALREADY_INITIALIZED 0x80990001
#define BGFT_ALREADY_INSTALLED 0x80990088

/* Exported by the stub library but not declared in the OpenOrbis header. */
int32_t sceBgftServiceDownloadRegisterTask(OrbisBgftDownloadParam *params,
                                           OrbisBgftTaskId *taskId);

static void *s_heap;
static int s_initialized;

int bgft_init(void)
{
    OrbisBgftInitParams params;
    int ret;

    if (s_initialized)
        return 0;

    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_BGFT);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NETCTL);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_COMMON_DIALOG);
    sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_APP_INST_UTIL);

    s_heap = mmap(NULL, BGFT_HEAP_SIZE, PROT_READ | PROT_WRITE,
                  MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (s_heap == MAP_FAILED) {
        log_printf("bgft: mmap failed\n");
        s_heap = NULL;
        return -1;
    }

    memset(&params, 0, sizeof(params));
    params.heap = s_heap;
    params.heapSize = BGFT_HEAP_SIZE;

    ret = sceBgftServiceIntInit(&params);
    log_printf("bgft: init 0x%08X\n", ret);
    if (ret != 0 && ret != BGFT_ALREADY_INITIALIZED)
        return ret;

    s_initialized = 1;
    return 0;
}

void bgft_shutdown(void)
{
    if (!s_initialized)
        return;

    sceBgftServiceIntTerm();
    if (s_heap)
        munmap(s_heap, BGFT_HEAP_SIZE);
    s_heap = NULL;
    s_initialized = 0;
}

int bgft_register(const char *content_url, uint64_t pkg_size)
{
    OrbisBgftDownloadParam params;
    OrbisBgftTaskId task_id = -1;
    int32_t user_id = 0;
    int ret;

    ret = bgft_init();
    if (ret != 0)
        return ret;

    sceUserServiceGetForegroundUser(&user_id);

    memset(&params, 0, sizeof(params));
    params.userId = user_id;
    params.entitlementType = 5;
    params.id = "";
    params.contentUrl = content_url;
    params.contentExUrl = "";
    params.contentName = APP_TITLE;
    params.iconPath = "";
    params.skuId = "";
    params.option = ORBIS_BGFT_TASK_OPT_DISABLE_CDN_QUERY_PARAM;
    params.playgoScenarioId = "0";
    params.releaseDate = "";
    params.packageType = "PS4GD";
    params.packageSubType = "";
    params.packageSize = (uint32_t)pkg_size;

    ret = sceBgftServiceDownloadRegisterTask(&params, &task_id);
    log_printf("bgft: register 0x%08X task %d\n", ret, task_id);
    if (ret == BGFT_ALREADY_INSTALLED)
        return 0;
    if (ret != 0 || task_id == -1)
        return ret != 0 ? ret : -1;

    ret = sceBgftServiceIntDownloadStartTask(task_id);
    log_printf("bgft: start task %d 0x%08X\n", task_id, ret);
    return ret;
}
