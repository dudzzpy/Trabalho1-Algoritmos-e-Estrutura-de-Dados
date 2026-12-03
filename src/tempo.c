#define _POSIX_C_SOURCE 200809L
#include "tempo.h"

#ifdef _WIN32
#include <windows.h>

int64_t tempo_ns(void)
{
    static LARGE_INTEGER freq;
    LARGE_INTEGER c;
    if (freq.QuadPart == 0) QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&c);
    /* separa segundos e resto para nao estourar o int64 */
    int64_t seg = c.QuadPart / freq.QuadPart;
    int64_t resto = c.QuadPart % freq.QuadPart;
    return seg * 1000000000LL + resto * 1000000000LL / freq.QuadPart;
}
#else
#include <time.h>

int64_t tempo_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + ts.tv_nsec;
}
#endif
