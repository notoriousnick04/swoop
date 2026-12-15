#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <orbis/Bgft.h>
#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>

#include "bgft.h"
#include "config.h"

#define BGFT_HEAP_SIZE (1024 * 1024)

/* The OpenOrbis header only declares the Int (internal) variants, but the
 * stub library also exports the public ones that regular apps use. */
int32_t sceBgftServiceInit(OrbisBgftInitParams *params);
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

    ret = sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_BGFT);
    if (ret < 0) {
        printf("bgft: cannot load module 0x%08X\n", ret);
        return -1;
    }

    s_heap = malloc(BGFT_HEAP_SIZE);
    if (!s_heap)
        return -1;
    memset(s_heap, 0, BGFT_HEAP_SIZE);

    memset(&params, 0, sizeof(params));
    params.heap = s_heap;
    params.heapSize = BGFT_HEAP_SIZE;

    ret = sceBgftServiceInit(&params);
    if (ret < 0) {
        printf("bgft: public init failed 0x%08X, trying internal\n", ret);
        ret = sceBgftServiceIntInit(&params);
    }
    if (ret < 0) {
        printf("bgft: init failed 0x%08X\n", ret);
        free(s_heap);
        s_heap = NULL;
        return -1;
    }

    s_initialized = 1;
    return 0;
}

void bgft_shutdown(void)
{
    if (!s_initialized)
        return;

    sceBgftServiceIntTerm();
    free(s_heap);
    s_heap = NULL;
    s_initialized = 0;
}

int bgft_register(const char *content_url, uint64_t pkg_size)
{
    OrbisBgftDownloadParam params;
    OrbisBgftTaskId task_id = -1;
    int32_t user_id = 0;
    int ret;

    if (!s_initialized && bgft_init() != 0)
        return -1;

    ret = sceUserServiceGetForegroundUser(&user_id);
    if (ret < 0) {
        printf("bgft: no foreground user 0x%08X\n", ret);
        return -1;
    }

    memset(&params, 0, sizeof(params));
    params.userId = user_id;
    params.entitlementType = 5;
    params.id = CONTENT_ID;
    params.contentUrl = content_url;
    params.contentExUrl = "";
    params.contentName = APP_TITLE;
    params.iconPath = "";
    params.skuId = "";
    params.option = ORBIS_BGFT_TASK_OPT_DISABLE_CDN_QUERY_PARAM;
    params.playgoScenarioId = "0";
    params.releaseDate = "";
    params.packageType = "gp";
    params.packageSubType = "";
    params.packageSize = (uint32_t)pkg_size;

    ret = sceBgftServiceDownloadRegisterTask(&params, &task_id);
    if (ret < 0) {
        printf("bgft: public register failed 0x%08X, trying internal\n", ret);
        ret = sceBgftServiceIntDownloadRegisterTask(&params, &task_id);
    }
    if (ret < 0) {
        printf("bgft: register failed 0x%08X\n", ret);
        return ret;
    }

    return (int)task_id;
}
