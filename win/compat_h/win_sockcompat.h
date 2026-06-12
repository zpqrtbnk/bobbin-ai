/* BSD/POSIX socket compatibility shim for MSVC builds.
 *
 * src/control_socket.c (AF_UNIX) and src/periph/uthernet2.c (AF_INET)
 * use a small subset of the BSD sockets API plus poll(), fcntl() and
 * read()/write()/close() on socket descriptors. This header maps all
 * of that onto Winsock2:
 *
 *  - socket/connect/bind/listen/accept/send/recv/getsockopt are routed
 *    through bobbin_wsa_* wrappers that translate WSAGetLastError()
 *    into the equivalent CRT errno values (EAGAIN/EWOULDBLOCK/
 *    EINPROGRESS/...) so the existing errno checks keep working.
 *  - read()/write()/close() on these fds become recv()/send()/
 *    closesocket() (none of these two files use them on file fds).
 *  - fcntl(fd, F_GETFL/F_SETFL, O_NONBLOCK) becomes an ioctlsocket()
 *    based shim.
 *  - poll() becomes WSAPoll() (struct pollfd/POLLIN/POLLOUT etc. are
 *    provided directly by winsock2.h).
 *  - AF_UNIX / struct sockaddr_un come from <afunix.h>.
 */
#ifndef BOBBIN_WIN32_SOCKCOMPAT_H
#define BOBBIN_WIN32_SOCKCOMPAT_H

#ifndef _WIN32
#error "win_sockcompat.h is for Windows builds only"
#endif

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif

/* bobbin-internal.h defines macros - BYTE(b)/WORD(lo,hi) and the
 * processor-flag-bit macro PINT (== 2) - that collide with the
 * windows.h BYTE/WORD/PINT type names (e.g. "typedef int near *PINT;"
 * becomes "typedef int near *2;"). Hide them while pulling in the
 * Windows headers, then restore them for the rest of the translation
 * unit. */
#pragma push_macro("BYTE")
#pragma push_macro("WORD")
#pragma push_macro("PINT")
#undef BYTE
#undef WORD
#undef PINT

#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <afunix.h>
#include <windows.h>

#pragma pop_macro("PINT")
#pragma pop_macro("WORD")
#pragma pop_macro("BYTE")

#pragma comment(lib, "ws2_32.lib")

#include <stddef.h>
#include <errno.h>

#ifndef _SSIZE_T_DEFINED
#include <BaseTsd.h>
typedef SSIZE_T ssize_t;
#define _SSIZE_T_DEFINED
#endif

#ifdef __cplusplus
extern "C" {
#endif

int bobbin_wsa_socket(int af, int type, int protocol);
int bobbin_wsa_connect(int fd, const struct sockaddr *addr, socklen_t len);
int bobbin_wsa_bind(int fd, const struct sockaddr *addr, socklen_t len);
int bobbin_wsa_listen(int fd, int backlog);
int bobbin_wsa_accept(int fd, struct sockaddr *addr, socklen_t *len);
ssize_t bobbin_wsa_send(int fd, const void *buf, size_t len, int flags);
ssize_t bobbin_wsa_recv(int fd, void *buf, size_t len, int flags);
int bobbin_wsa_getsockopt(int fd, int level, int optname, void *optval, socklen_t *optlen);
int bobbin_wsa_close(int fd);
int bobbin_sock_fcntl(int fd, int cmd, ...);

#ifdef __cplusplus
}
#endif

#ifndef BOBBIN_SOCKCOMPAT_IMPL

#undef close
#define socket(af, type, proto)        bobbin_wsa_socket((af), (type), (proto))
#define connect(fd, addr, len)         bobbin_wsa_connect((fd), (addr), (socklen_t)(len))
#define bind(fd, addr, len)            bobbin_wsa_bind((fd), (addr), (socklen_t)(len))
#define listen(fd, backlog)            bobbin_wsa_listen((fd), (backlog))
#define accept(fd, addr, len)          bobbin_wsa_accept((fd), (addr), (len))
#define send(fd, buf, len, flags)      bobbin_wsa_send((fd), (buf), (len), (flags))
#define recv(fd, buf, len, flags)      bobbin_wsa_recv((fd), (buf), (len), (flags))
#define getsockopt(fd, lvl, opt, v, l) bobbin_wsa_getsockopt((fd), (lvl), (opt), (v), (l))
#define close(fd)                      bobbin_wsa_close((fd))
#define read(fd, buf, n)                bobbin_wsa_recv((fd), (buf), (n), 0)
#define write(fd, buf, n)               bobbin_wsa_send((fd), (buf), (n), 0)
#define fcntl                           bobbin_sock_fcntl
#define poll(fds, nfds, timeout)        WSAPoll((fds), (nfds), (timeout))

#endif /* BOBBIN_SOCKCOMPAT_IMPL */

#ifndef F_GETFL
#define F_GETFL 1
#endif
#ifndef F_SETFL
#define F_SETFL 2
#endif
#ifndef O_NONBLOCK
#define O_NONBLOCK 0x80000
#endif

#endif /* BOBBIN_WIN32_SOCKCOMPAT_H */
