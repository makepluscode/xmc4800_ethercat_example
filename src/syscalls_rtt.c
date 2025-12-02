/*
 * Minimal syscalls implementation to redirect printf to Segger RTT
 */

#include <errno.h>
#include <sys/stat.h>
#include <sys/times.h>
#include <sys/unistd.h>
#include "SEGGER_RTT.h"

#undef errno
extern int errno;

/*
 * Redirect stdout/stderr to RTT Channel 0
 */
int _write(int file, char *ptr, int len)
{
    if (file == STDOUT_FILENO || file == STDERR_FILENO)
    {
        SEGGER_RTT_Write(0, ptr, len);
        return len;
    }

    errno = EBADF;
    return -1;
}

/* Stub implementations for other syscalls */
int _close(int file)
{
    return -1;
}

int _fstat(int file, struct stat *st)
{
    st->st_mode = S_IFCHR;
    return 0;
}

int _isatty(int file)
{
    return 1;
}

int _lseek(int file, int ptr, int dir)
{
    return 0;
}

int _read(int file, char *ptr, int len)
{
    return 0;
}

/*
 * Simple heap implementation for dynamic memory allocation
 */
caddr_t _sbrk(int incr)
{
    extern char __bss_end;      /* Defined by XMC4800 linker script */
    extern char __stack_start;  /* Defined by XMC4800 linker script */
    static char *heap_end = 0;
    char *prev_heap_end;

    if (heap_end == 0)
    {
        heap_end = &__bss_end;
    }

    prev_heap_end = heap_end;

    /* Check if we have enough memory (leave some space for stack) */
    if (heap_end + incr > &__stack_start)
    {
        errno = ENOMEM;
        return (caddr_t) -1;
    }

    heap_end += incr;
    return (caddr_t) prev_heap_end;
}
