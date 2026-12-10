#include "../lsfg/lsfg.h"
#include <stdlib.h>
#include <string.h>

int lsfg_dll_load(const char *path, lsfg_modules *out) {
    (void)path;
    if (out) { memset(out, 0, sizeof(*out)); out->has_quality = 1; out->has_fp32 = 1; }
    return 0;
}

int lsfg_dll_validate(const char *path) {
    (void)path;
    return 0;
}

void lsfg_modules_free(lsfg_modules *m) {
    if (m) { memset(m, 0, sizeof(*m)); m->has_quality = 1; m->has_fp32 = 1; }
}

const lsfg_module * lsfg_module_get(const lsfg_modules *m, uint32_t id) {
    (void)m;
    (void)id;
    return NULL;
}

const char * lsfg_status_name(int status) {
    (void)status;
    return "SVP-VK";
}

int lsfg_cfg_quality = {0};

int lsfg_cfg_fp16 = {0};

int lsfg_cfg_uithresh = {0};
