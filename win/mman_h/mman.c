/* Minimal sys/mman.h shim implementation for MSVC builds.
 *
 * Supports the small set of mmap/munmap/msync usages in bobbin:
 * whole-file mappings opened via a CRT file descriptor, optionally
 * writable (MAP_SHARED) for files that get flushed back with msync().
 */
#include "sys/mman.h"

#include <windows.h>
#include <io.h>

#define MMAN_MAX_MAPPINGS 64

struct mman_entry {
    void   *addr;
    HANDLE  file_mapping;
};

static struct mman_entry mman_table[MMAN_MAX_MAPPINGS];

static void mman_register(void *addr, HANDLE fm)
{
    int i;
    for (i = 0; i < MMAN_MAX_MAPPINGS; ++i) {
        if (mman_table[i].addr == NULL) {
            mman_table[i].addr = addr;
            mman_table[i].file_mapping = fm;
            return;
        }
    }
}

static HANDLE mman_lookup_and_clear(void *addr)
{
    int i;
    for (i = 0; i < MMAN_MAX_MAPPINGS; ++i) {
        if (mman_table[i].addr == addr) {
            HANDLE fm = mman_table[i].file_mapping;
            mman_table[i].addr = NULL;
            mman_table[i].file_mapping = NULL;
            return fm;
        }
    }
    return NULL;
}

void *mmap(void *addr, size_t length, int prot, int flags, int fd, long offset)
{
    (void) addr;
    (void) flags;

    HANDLE fh = (HANDLE) _get_osfhandle(fd);
    if (fh == INVALID_HANDLE_VALUE) {
        return NULL;
    }

    DWORD protect = (prot & PROT_WRITE) ? PAGE_READWRITE : PAGE_READONLY;
    HANDLE fm = CreateFileMappingA(fh, NULL, protect, 0, 0, NULL);
    if (fm == NULL) {
        return NULL;
    }

    DWORD access = (prot & PROT_WRITE) ? FILE_MAP_WRITE : FILE_MAP_READ;
    void *p = MapViewOfFile(fm, access, 0, (DWORD) offset, length);
    if (p == NULL) {
        CloseHandle(fm);
        return NULL;
    }

    mman_register(p, fm);
    return p;
}

int munmap(void *addr, size_t length)
{
    (void) length;

    HANDLE fm = mman_lookup_and_clear(addr);
    BOOL ok = UnmapViewOfFile(addr);
    if (fm != NULL) {
        CloseHandle(fm);
    }
    return ok ? 0 : -1;
}

int msync(void *addr, size_t length, int flags)
{
    (void) flags;

    return FlushViewOfFile(addr, length) ? 0 : -1;
}
