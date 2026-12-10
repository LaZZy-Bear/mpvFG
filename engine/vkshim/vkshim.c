#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <android/log.h>
#include <stdio.h>
static int shim_log_on(void) {
    int en = 0;
    FILE *cf = fopen("/sdcard/mpv/lsfg.conf", "r");
    if (cf) {
        char ln[128u];
        while (fgets(ln, sizeof(ln), cf)) {
            int lv = 0;
            if (sscanf(ln, "log=%d", &lv) == 1) en = lv ? 1 : 0;
        }
        fclose(cf);
    }
    return en;
}

#include <stdlib.h>
#include <string.h>

#define TARGET_LAYER "VK_LAYER_LSFG_framegen"

static void shim_log(const char *msg) {
    __android_log_print(ANDROID_LOG_INFO, "LSFG_SHIM", "%s", msg);
    FILE *f = (shim_log_on() ? fopen("/sdcard/mpv/lsfg_log.txt", "a") : NULL);
    if (f) { fprintf(f, "[SHIM] %s\n", msg); fclose(f); }
}

static void *get_sys_vk(void) {
    static void *h = NULL;
    if (!h) {
        h = dlopen("libvulkan.so", RTLD_NOW | RTLD_LOCAL);
        if (!h) h = dlopen("/system/lib64/libvulkan.so", RTLD_NOW | RTLD_LOCAL);
    }
    return h;
}

VKAPI_ATTR VkResult VKAPI_CALL vkCreateInstance(
    const VkInstanceCreateInfo *pCreateInfo,
    const VkAllocationCallbacks *pAllocator,
    VkInstance *pInstance)
{
    void *h = get_sys_vk();
    if (!h) return VK_ERROR_INITIALIZATION_FAILED;
    PFN_vkCreateInstance real_ci = (PFN_vkCreateInstance)dlsym(h, "vkCreateInstance");
    PFN_vkEnumerateInstanceLayerProperties real_enum =
        (PFN_vkEnumerateInstanceLayerProperties)dlsym(h, "vkEnumerateInstanceLayerProperties");
    if (!real_ci) return VK_ERROR_INITIALIZATION_FAILED;

    int layer_found = 0;
    if (real_enum) {
        uint32_t cnt = 0;
        real_enum(&cnt, NULL);
        if (cnt > 0 && cnt < 128) {
            VkLayerProperties props[128];
            if (real_enum(&cnt, props) == VK_SUCCESS) {
                for (uint32_t i = 0; i < cnt; i++) {
                    if (strcmp(props[i].layerName, TARGET_LAYER) == 0) {
                        layer_found = 1;
                        break;
                    }
                }
            }
        }
    }

    int already = 0;
    for (uint32_t i = 0; i < pCreateInfo->enabledLayerCount; i++) {
        if (strcmp(pCreateInfo->ppEnabledLayerNames[i], TARGET_LAYER) == 0) already = 1;
    }

    VkInstanceCreateInfo mod = *pCreateInfo;
    const char **layers = NULL;
    if (layer_found && !already) {
        layers = (const char **)malloc((mod.enabledLayerCount + 1) * sizeof(char *));
        if (layers) {
            for (uint32_t i = 0; i < mod.enabledLayerCount; i++)
                layers[i] = mod.ppEnabledLayerNames[i];
            layers[mod.enabledLayerCount++] = TARGET_LAYER;
            mod.ppEnabledLayerNames = layers;
        }
    }

    VkResult r = real_ci(&mod, pAllocator, pInstance);
    free(layers);

    char buf[256];
    snprintf(buf, sizeof(buf), "vkCreateInstance: layer_found=%d, injected=%d, result=%d",
             layer_found, (layer_found && !already), (int)r);
    shim_log(buf);
    return r;
}

VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(
    VkInstance instance,
    const char *pName)
{
    if (pName) {
        if (strcmp(pName, "vkCreateInstance") == 0)
            return (PFN_vkVoidFunction)vkCreateInstance;
        if (strcmp(pName, "vkGetInstanceProcAddr") == 0)
            return (PFN_vkVoidFunction)vkGetInstanceProcAddr;
    }
    void *h = get_sys_vk();
    if (!h) return NULL;
    PFN_vkGetInstanceProcAddr real_gipa =
        (PFN_vkGetInstanceProcAddr)dlsym(h, "vkGetInstanceProcAddr");
    return real_gipa ? real_gipa(instance, pName) : NULL;
}
