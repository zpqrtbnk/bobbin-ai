/* Minimal sys/mman.h shim for building bobbin with MSVC (cl.exe).
 *
 * Implements just enough of POSIX mmap/munmap/msync (for whole-file,
 * fd-based mappings) to support util.c's mmapfile() and the
 * munmap()/msync() calls in format/nib.c and format/dsk.c.
 */
#ifndef BOBBIN_WIN32_SYS_MMAN_H
#define BOBBIN_WIN32_SYS_MMAN_H

#ifndef _WIN32
#error "This sys/mman.h shim is for Windows builds only"
#endif

#include <stddef.h>

#define PROT_READ   0x1
#define PROT_WRITE  0x2

#define MAP_SHARED  0x01
#define MAP_PRIVATE 0x02

#define MAP_FAILED  ((void *)0)

#define MS_ASYNC    0x0001
#define MS_SYNC     0x0004
#define MS_INVALIDATE 0x0002

#ifdef __cplusplus
extern "C" {
#endif

void *mmap(void *addr, size_t length, int prot, int flags, int fd, long offset);
int munmap(void *addr, size_t length);
int msync(void *addr, size_t length, int flags);

#ifdef __cplusplus
}
#endif

#endif /* BOBBIN_WIN32_SYS_MMAN_H */
