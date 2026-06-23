/* termios / non-blocking stdin compatibility shim for MSVC builds.
 *
 * interfaces/simple.c uses POSIX termios + fcntl(O_NONBLOCK) + read()
 * to do raw, non-blocking, character-at-a-time terminal input. This
 * header provides a Windows Console based equivalent:
 *
 *  - struct termios / tcgetattr / tcsetattr map ICANON+ECHO to the
 *    console's ENABLE_LINE_INPUT / ENABLE_ECHO_INPUT / ENABLE_PROCESSED_INPUT
 *    modes.
 *  - fcntl(fd, F_GETFL/F_SETFL, O_NONBLOCK) just tracks a per-fd flag.
 *  - read() is replaced by bobbin_read(), which honours that flag: for
 *    a console fd it polls pending input records (translating arrow
 *    keys to the ESC '[' 'C'/'D' sequences the emulator expects); for
 *    a pipe it uses PeekNamedPipe; for a regular file it just reads.
 *  - fcntl(fd, F_SETFL, ...) also forces the fd into binary mode
 *    (_setmode(fd, _O_BINARY)). The CRT's default text mode makes
 *    _read() look ahead past a trailing '\r' for a paired '\n' via a
 *    second, BLOCKING read -- which hangs forever if the pipe has
 *    nothing queued past that '\r' yet (e.g. a lone RETURN keypress
 *    injected over stdin). Binary mode disables that translation, so
 *    _read() behaves as bobbin_read() below assumes: a thin, always
 *    non-blocking-safe wrapper over ReadFile.
 */
#ifndef BOBBIN_WIN32_TERMIOS_H
#define BOBBIN_WIN32_TERMIOS_H

#ifndef _WIN32
#error "win_termios.h is for Windows builds only"
#endif

/* Suppress the CRT's nonstandard read()/write()/open()/close()/etc.
 * declarations in <io.h>, since we redefine read() below with a
 * POSIX-compatible (ssize_t-returning) signature that would otherwise
 * conflict with corecrt_io.h's `int read(int, void*, unsigned int)`. */
#define _CRT_DECLARE_NONSTDC_NAMES 0
#include <io.h>
#ifndef open
#define open _open
#endif

#include <stddef.h>

#ifndef _SSIZE_T_DEFINED
#include <BaseTsd.h>
typedef SSIZE_T ssize_t;
#define _SSIZE_T_DEFINED
#endif

typedef int tcflag_t;
typedef unsigned char cc_t;

#define NCCS 8
#define VMIN  0
#define VTIME 1

#define ICANON 0x0001
#define ECHO   0x0002
#define IXANY  0x0004

#define TCSANOW 0

struct termios {
    tcflag_t c_iflag;
    tcflag_t c_lflag;
    cc_t     c_cc[NCCS];
};

#ifndef F_GETFL
#define F_GETFL 1
#endif
#ifndef F_SETFL
#define F_SETFL 2
#endif
#ifndef O_NONBLOCK
#define O_NONBLOCK 0x80000
#endif

#ifdef __cplusplus
extern "C" {
#endif

int bobbin_tcgetattr(int fd, struct termios *t);
int bobbin_tcsetattr(int fd, int actions, const struct termios *t);
int bobbin_fcntl(int fd, int cmd, ...);
int bobbin_isatty(int fd);
ssize_t bobbin_read(int fd, void *buf, size_t count);

#ifdef __cplusplus
}
#endif

#define tcgetattr bobbin_tcgetattr
#define tcsetattr bobbin_tcsetattr
#define fcntl bobbin_fcntl
#define isatty bobbin_isatty
#define read bobbin_read

#endif /* BOBBIN_WIN32_TERMIOS_H */
