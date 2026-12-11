#pragma once
#include <sys/stat.h>
#include <string.h>
#define CONF_LINE_LEN 128u

_Atomic int g_lsfg_log          = -1;
static _Atomic int g_hz         = 90;
static _Atomic int g_quality    = 0;
static _Atomic int g_fp16       = 1;
static _Atomic int g_scale      = 48;
static _Atomic int g_uithresh   = 35;
static _Atomic int g_sub_shield = 1;
static _Atomic int g_fsr        = 1;
static _Atomic int g_sharp      = 45;
static _Atomic int g_algo       = 2;
static _Atomic int g_sad_cut    = 45;
static _Atomic int g_smooth     = 60;
_Atomic int g_auto_delay        = 30;
_Atomic int g_auto_scan         = 15;

static void lsfg_poll_conf(void) {
    static time_t last_check = 0;
    static time_t last_mtime = 0;
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    if (last_check != 0 && ts.tv_sec - last_check < 2) return;
    last_check = ts.tv_sec;

    struct stat st;
    if (stat("/sdcard/mpv/mpvfg.conf", &st) != 0) return;
    if (st.st_mtime == last_mtime) return;
    last_mtime = st.st_mtime;

    FILE *f = fopen("/sdcard/mpv/mpvfg.conf", "r");
    if (!f) return;
    char line[CONF_LINE_LEN];
    while (fgets(line, sizeof(line), f)) {
        int val = 0;
        if (sscanf(line, "on=%d", &val) == 1)         atomic_store(&g_on, val ? 1 : 0);
        if (sscanf(line, "log=%d", &val) == 1)        atomic_store(&g_lsfg_log, val ? 1 : 0);
        if (sscanf(line, "fsr=%d", &val) == 1)        atomic_store(&g_fsr, val ? 1 : 0);
        if (sscanf(line, "sharp=%d", &val) == 1)      atomic_store(&g_sharp, val < 0 ? 0 : (val > 100 ? 100 : val));
        if (sscanf(line, "sub_shield=%d", &val) == 1) atomic_store(&g_sub_shield, val < 0 ? 0 : (val > 2 ? 2 : val));
        if (sscanf(line, "mult=%d", &val) == 1)       atomic_store(&g_mult, val < 2 ? 2 : (val > 4 ? 4 : val));
        if (sscanf(line, "target=%d", &val) == 1)     atomic_store(&g_target, val < 0 ? 0 : val);
        if (sscanf(line, "scale=%d", &val) == 1)      atomic_store(&g_scale, val < 35 ? 35 : (val > 100 ? 100 : val));
        if (sscanf(line, "flow=%d", &val) == 1)       atomic_store(&g_flow, val < 20 ? 20 : (val > 100 ? 100 : val));
        if (sscanf(line, "hz=%d", &val) == 1)         atomic_store(&g_hz, val < 60 ? 60 : (val > 240 ? 240 : val));
        if (sscanf(line, "quality=%d", &val) == 1)    atomic_store(&g_quality, val ? 1 : 0);
        if (sscanf(line, "fp16=%d", &val) == 1)       atomic_store(&g_fp16, val ? 1 : 0);
        if (sscanf(line, "ui_thresh=%d", &val) == 1)  atomic_store(&g_uithresh, val < 0 ? 0 : (val > 100 ? 100 : val));
        if (strncmp(line, "algo=auto", 9) == 0)        atomic_store(&g_algo, 2);
        else if (strncmp(line, "algo=anime", 10) == 0) atomic_store(&g_algo, 0);
        else if (strncmp(line, "algo=movie", 10) == 0) atomic_store(&g_algo, 1);
        else if (sscanf(line, "algo=%d", &val) == 1)   atomic_store(&g_algo, val < 0 ? 0 : (val > 2 ? 2 : val));
        if (sscanf(line, "sad_cut=%d", &val) == 1)     atomic_store(&g_sad_cut, val < 10 ? 10 : (val > 100 ? 100 : val));
        if (sscanf(line, "smooth=%d", &val) == 1)      atomic_store(&g_smooth, val < 0 ? 0 : (val > 100 ? 100 : val));
        if (sscanf(line, "auto_delay=%d", &val) == 1)  atomic_store(&g_auto_delay, val < 0 ? 0 : (val > 180 ? 180 : val));
        if (sscanf(line, "auto_scan=%d", &val) == 1)   atomic_store(&g_auto_scan, val < 3 ? 3 : (val > 60 ? 60 : val));
    }
    fclose(f);
    int al_ = atomic_load(&g_algo);
    VLOG("Reloaded mpvfg.conf -> on=%d, algo=%s(delay=%ds,scan=%ds), sad_cut=%d, smooth=%d, fsr=%d, sharp=%d%%, sub_shield=%d, scale=%d%%, hz=%d",
         atomic_load(&g_on), (al_ == 2 ? "auto" : (al_ ? "movie" : "anime")),
         atomic_load(&g_auto_delay), atomic_load(&g_auto_scan),
         atomic_load(&g_sad_cut), atomic_load(&g_smooth),
         atomic_load(&g_fsr), atomic_load(&g_sharp), atomic_load(&g_sub_shield), atomic_load(&g_scale), atomic_load(&g_hz));
}
