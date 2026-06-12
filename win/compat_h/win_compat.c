/* Implementation of the clock_gettime()/nanosleep() shims declared in
 * win_compat.h.
 */
#include "win_compat.h"

#include <windows.h>

#define NS_PER_SEC 1000000000LL

int bobbin_clock_gettime(int clk_id, struct timespec *ts)
{
    if (clk_id == CLOCK_MONOTONIC) {
        static LARGE_INTEGER freq;
        static int have_freq = 0;
        LARGE_INTEGER now;

        if (!have_freq) {
            QueryPerformanceFrequency(&freq);
            have_freq = 1;
        }
        QueryPerformanceCounter(&now);

        ts->tv_sec  = (time_t)(now.QuadPart / freq.QuadPart);
        ts->tv_nsec = (long)(((now.QuadPart % freq.QuadPart) * NS_PER_SEC) / freq.QuadPart);
        return 0;
    } else {
        /* CLOCK_REALTIME and anything else: wall-clock time. */
        FILETIME ft;
        ULARGE_INTEGER t;

        GetSystemTimeAsFileTime(&ft);
        t.LowPart = ft.dwLowDateTime;
        t.HighPart = ft.dwHighDateTime;

        /* FILETIME is 100ns intervals since 1601-01-01;
         * convert to seconds/nanoseconds since the Unix epoch. */
        const unsigned long long EPOCH_DIFF = 11644473600ULL;
        unsigned long long ticks = t.QuadPart;

        ts->tv_sec  = (time_t)(ticks / 10000000ULL - EPOCH_DIFF);
        ts->tv_nsec = (long)((ticks % 10000000ULL) * 100);
        return 0;
    }
}

int bobbin_nanosleep(const struct timespec *req, struct timespec *rem)
{
    DWORD ms = (DWORD)(req->tv_sec * 1000 + (req->tv_nsec + 999999) / 1000000);
    Sleep(ms);
    if (rem != NULL) {
        rem->tv_sec = 0;
        rem->tv_nsec = 0;
    }
    return 0;
}
