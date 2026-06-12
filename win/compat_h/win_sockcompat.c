/* Implementation of the Winsock-based socket shims declared in
 * win_sockcompat.h.
 */
#define BOBBIN_SOCKCOMPAT_IMPL
#include "win_sockcompat.h"

#include <stdarg.h>

static int wsa_started = 0;

static void ensure_wsa_started(void)
{
    if (!wsa_started) {
        WSADATA wsadata;
        WSAStartup(MAKEWORD(2, 2), &wsadata);
        wsa_started = 1;
    }
}

// Translate the last Winsock error into the equivalent CRT errno value,
// so that callers' existing errno == EAGAIN/EWOULDBLOCK/EINPROGRESS
// checks keep working.
static void set_errno_from_wsa(void)
{
    int e = WSAGetLastError();
    switch (e) {
    case WSAEWOULDBLOCK: errno = EWOULDBLOCK; break;
    case WSAEINPROGRESS: errno = EINPROGRESS; break;
    case WSAEINTR:       errno = EINTR;       break;
    case WSAECONNRESET:  errno = ECONNRESET;  break;
    case WSAECONNABORTED: errno = ECONNABORTED; break;
    case WSAECONNREFUSED: errno = ECONNREFUSED; break;
    case WSAEADDRINUSE:  errno = EADDRINUSE;  break;
    case WSAENOTCONN:    errno = ENOTCONN;    break;
    case WSAETIMEDOUT:   errno = ETIMEDOUT;   break;
    default:             errno = e;           break;
    }
}

int bobbin_wsa_socket(int af, int type, int protocol)
{
    ensure_wsa_started();
    SOCKET s = socket(af, type, protocol);
    if (s == INVALID_SOCKET) {
        set_errno_from_wsa();
        return -1;
    }
    return (int) s;
}

int bobbin_wsa_connect(int fd, const struct sockaddr *addr, socklen_t len)
{
    if (connect((SOCKET) fd, addr, (int) len) == SOCKET_ERROR) {
        set_errno_from_wsa();
        return -1;
    }
    return 0;
}

int bobbin_wsa_bind(int fd, const struct sockaddr *addr, socklen_t len)
{
    if (bind((SOCKET) fd, addr, (int) len) == SOCKET_ERROR) {
        set_errno_from_wsa();
        return -1;
    }
    return 0;
}

int bobbin_wsa_listen(int fd, int backlog)
{
    if (listen((SOCKET) fd, backlog) == SOCKET_ERROR) {
        set_errno_from_wsa();
        return -1;
    }
    return 0;
}

int bobbin_wsa_accept(int fd, struct sockaddr *addr, socklen_t *len)
{
    SOCKET s = accept((SOCKET) fd, addr, len);
    if (s == INVALID_SOCKET) {
        set_errno_from_wsa();
        return -1;
    }
    return (int) s;
}

ssize_t bobbin_wsa_send(int fd, const void *buf, size_t len, int flags)
{
    int n = send((SOCKET) fd, (const char *) buf, (int) len, flags);
    if (n == SOCKET_ERROR) {
        set_errno_from_wsa();
        return -1;
    }
    return (ssize_t) n;
}

ssize_t bobbin_wsa_recv(int fd, void *buf, size_t len, int flags)
{
    int n = recv((SOCKET) fd, (char *) buf, (int) len, flags);
    if (n == SOCKET_ERROR) {
        set_errno_from_wsa();
        return -1;
    }
    return (ssize_t) n;
}

int bobbin_wsa_getsockopt(int fd, int level, int optname, void *optval, socklen_t *optlen)
{
    if (getsockopt((SOCKET) fd, level, optname, (char *) optval, optlen) == SOCKET_ERROR) {
        set_errno_from_wsa();
        return -1;
    }
    return 0;
}

int bobbin_wsa_close(int fd)
{
    if (closesocket((SOCKET) fd) == SOCKET_ERROR) {
        set_errno_from_wsa();
        return -1;
    }
    return 0;
}

int bobbin_sock_fcntl(int fd, int cmd, ...)
{
    if (cmd == F_GETFL) {
        return 0;
    } else if (cmd == F_SETFL) {
        va_list ap;
        va_start(ap, cmd);
        int arg = va_arg(ap, int);
        va_end(ap);

        u_long mode = (arg & O_NONBLOCK) ? 1 : 0;
        ioctlsocket((SOCKET) fd, FIONBIO, &mode);
        return 0;
    }
    return 0;
}
