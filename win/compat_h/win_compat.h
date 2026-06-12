/* General POSIX compatibility shims for building bobbin with MSVC.
 *
 * Covers bits of <time.h>, <signal.h> and <sys/types.h> that the
 * Linux/macOS build relies on but that MSVC's CRT does not provide.
 */
#ifndef BOBBIN_WIN32_COMPAT_H
#define BOBBIN_WIN32_COMPAT_H

#ifndef _WIN32
#error "win_compat.h is for Windows builds only"
#endif

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <stdlib.h>
#include <time.h>

#ifndef _SSIZE_T_DEFINED
#include <BaseTsd.h>
typedef SSIZE_T ssize_t;
#define _SSIZE_T_DEFINED
#endif

/* clock_gettime()/CLOCK_MONOTONIC ------------------------------------- */

#ifndef CLOCK_MONOTONIC
#define CLOCK_MONOTONIC 1
#endif
#ifndef CLOCK_REALTIME
#define CLOCK_REALTIME  0
#endif

#ifdef __cplusplus
extern "C" {
#endif

int bobbin_clock_gettime(int clk_id, struct timespec *ts);
int bobbin_nanosleep(const struct timespec *req, struct timespec *rem);

#ifdef __cplusplus
}
#endif

#define clock_gettime bobbin_clock_gettime
#define nanosleep bobbin_nanosleep

/* alarm()/SIGALRM ------------------------------------------------------
 * Windows has neither. bobbin only uses alarm(1) to schedule periodic
 * --watch checks (see watch.c, which is special-cased for Windows to
 * use elapsed wall-clock time instead of SIGALRM). Make alarm() a
 * harmless no-op for any other (theoretical) caller.
 */
#ifndef SIGALRM
#define SIGALRM 14
#endif
#ifndef SIGQUIT
#define SIGQUIT 3
#endif
#ifndef SIGWINCH
#define SIGWINCH 28
#endif

#define alarm(seconds) ((unsigned int)0)

/* usleep() ------------------------------------------------------------- */

#define usleep(usec) Sleep((DWORD)((usec) / 1000))

/* srandom()/random() ---------------------------------------------------- */

#define srandom(seed) srand((unsigned int)(seed))
#define random()      rand()

/* fseeko()/ftello() ------------------------------------------------------
 * off_t is just `long` on MSVC, but the 64-bit seek functions accept a
 * wider offset type, so this still works for the values bobbin uses. */

#define fseeko(fp, off, whence) _fseeki64((fp), (__int64)(off), (whence))
#define ftello(fp)              _ftelli64(fp)

#endif /* BOBBIN_WIN32_COMPAT_H */
