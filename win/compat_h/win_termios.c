/* Implementation of the termios / non-blocking read shims declared in
 * win_termios.h.
 */
#include "win_termios.h"

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <stdarg.h>
#include <string.h>

#define MAX_FDS 64
static int nonblock_flags[MAX_FDS];

int bobbin_isatty(int fd)
{
    return _isatty(fd);
}

int bobbin_tcgetattr(int fd, struct termios *t)
{
    (void) fd;

    memset(t, 0, sizeof *t);

    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode;
    if (h == INVALID_HANDLE_VALUE || !GetConsoleMode(h, &mode)) {
        errno = ENOTTY;
        return -1;
    }

    t->c_lflag = ICANON | ECHO;
    if (!(mode & ENABLE_LINE_INPUT)) t->c_lflag &= (tcflag_t)~ICANON;
    if (!(mode & ENABLE_ECHO_INPUT)) t->c_lflag &= (tcflag_t)~ECHO;

    t->c_cc[VMIN] = 1;
    t->c_cc[VTIME] = 0;
    return 0;
}

int bobbin_tcsetattr(int fd, int actions, const struct termios *t)
{
    (void) fd;
    (void) actions;

    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode;
    if (h == INVALID_HANDLE_VALUE || !GetConsoleMode(h, &mode)) {
        errno = ENOTTY;
        return -1;
    }

    if (t->c_lflag & ICANON) {
        mode |= ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT;
    } else {
        mode &= ~(DWORD)(ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT);
    }
    if (t->c_lflag & ECHO) {
        mode |= ENABLE_ECHO_INPUT;
    } else {
        mode &= ~(DWORD)ENABLE_ECHO_INPUT;
    }

    if (!SetConsoleMode(h, mode)) {
        errno = ENOTTY;
        return -1;
    }
    return 0;
}

int bobbin_fcntl(int fd, int cmd, ...)
{
    if (fd < 0 || fd >= MAX_FDS) {
        return 0;
    }

    if (cmd == F_GETFL) {
        return nonblock_flags[fd];
    } else if (cmd == F_SETFL) {
        va_list ap;
        va_start(ap, cmd);
        int arg = va_arg(ap, int);
        va_end(ap);
        nonblock_flags[fd] = arg & O_NONBLOCK;

        // The CRT's _read() defaults to text mode, which special-cases a
        // trailing '\r': it looks ahead for a paired '\n' to collapse into
        // a single '\n', issuing a second, BLOCKING read to do so. If the
        // pipe has nothing past that '\r' yet (e.g. a lone RETURN
        // keypress), that lookahead read blocks forever, freezing this
        // single-threaded emulator's main loop (and the control socket
        // polled from it). Binary mode disables that translation/lookahead
        // entirely, making _read() a thin, truly non-blocking-safe wrapper
        // over ReadFile as bobbin_read() below already assumes it is.
        _setmode(fd, _O_BINARY);
        return 0;
    }
    return 0;
}

// Read available console input, translating key events to bytes.
// Arrow keys are translated to the ESC '[' 'C'/'D' sequences that
// is_arrow_key() in interfaces/simple.c looks for.
static ssize_t console_read(void *buf, size_t count, int nonblocking)
{
    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    unsigned char *out = buf;
    size_t n = 0;

    for (;;) {
        DWORD nevents = 0;
        if (!GetNumberOfConsoleInputEvents(h, &nevents) || nevents == 0) {
            break;
        }

        INPUT_RECORD rec;
        DWORD got;
        if (!ReadConsoleInputW(h, &rec, 1, &got) || got == 0) {
            break;
        }
        if (rec.EventType != KEY_EVENT || !rec.Event.KeyEvent.bKeyDown) {
            continue;
        }

        WORD vk = rec.Event.KeyEvent.wVirtualKeyCode;
        WCHAR ch = rec.Event.KeyEvent.uChar.UnicodeChar;

        if (ch != 0) {
            if (n + 1 > count) break;
            out[n++] = (unsigned char) ch;
        } else if (vk == VK_LEFT || vk == VK_RIGHT) {
            if (n + 3 > count) break;
            out[n++] = 0x1B;
            out[n++] = '[';
            out[n++] = (vk == VK_LEFT) ? 'D' : 'C';
        } else {
            continue; // ignore other non-printing keys (shift, etc.)
        }

        if (n >= count) break;
    }

    if (n == 0) {
        if (nonblocking) {
            errno = EAGAIN;
            return -1;
        }
        return 0;
    }
    return (ssize_t) n;
}

ssize_t bobbin_read(int fd, void *buf, size_t count)
{
    if (fd == 0 && _isatty(0)) {
        return console_read(buf, count, nonblock_flags[0] & O_NONBLOCK);
    }

    if (fd >= 0 && fd < MAX_FDS && (nonblock_flags[fd] & O_NONBLOCK)) {
        HANDLE h = (HANDLE) _get_osfhandle(fd);
        if (h != INVALID_HANDLE_VALUE && GetFileType(h) == FILE_TYPE_PIPE) {
            DWORD avail = 0;
            if (!PeekNamedPipe(h, NULL, 0, NULL, &avail, NULL)) {
                return 0; // treat broken/closed pipe as EOF
            }
            if (avail == 0) {
                errno = EAGAIN;
                return -1;
            }
        }
    }

    return _read(fd, buf, (unsigned int) count);
}
