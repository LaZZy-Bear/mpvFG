#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
    if (argc < 2) return 1;
    FILE *f = fopen(argv, "rb");
    if (!f) return 1;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *buf = malloc(sz);
    if (!buf) { fclose(f); return 1; }
    fread(buf, 1, sz, f);
    fclose(f);

    const char old_s = "\0libvulkan.so\0";
    const char new_s = "\0libvkshim.so\0";
    int cnt = 0;
    for (long i = 0; i <= sz - 14; i++) {
        if (memcmp(buf + i, old_s, 14) == 0) {
            memcpy(buf + i, new_s, 14);
            cnt++;
        }
    }
    if (cnt > 0) {
        f = fopen(argv, "wb");
        if (f) { fwrite(buf, 1, sz, f); fclose(f); }
        printf("Patched %s (%d occurrences)\n", argv, cnt);
    }
    free(buf);
    return 0;
}
