#include <stddef.h>

/* Freestanding implementation; intentionally avoids hosted libc. */
int memcmp(const void *left, const void *right, size_t count) {
    const volatile unsigned char *a = (const volatile unsigned char *)left;
    const volatile unsigned char *b = (const volatile unsigned char *)right;
    for (size_t i = 0; i < count; ++i) {
        if (a[i] != b[i]) return (int)a[i] - (int)b[i];
    }
    return 0;
}
