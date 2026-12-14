/*
 * Minimal newlib glue so the link is clean. printf/snprintf work (nano.specs);
 * stdout is not wired anywhere on purpose - use board_log() so all output goes
 * through one path. Replace these if you add file I/O or semihosting.
 */
#include <errno.h>
#include <sys/stat.h>

int _write(int fd, char *ptr, int len)
{
    (void)fd;
    (void)ptr;
    return len;   /* discard */
}

int _read(int fd, char *ptr, int len)   { (void)fd; (void)ptr; (void)len; errno = EBADF; return -1; }
int _close(int fd)                      { (void)fd; errno = EBADF; return -1; }
int _lseek(int fd, int off, int whence) { (void)fd; (void)off; (void)whence; errno = EBADF; return -1; }
int _isatty(int fd)                     { (void)fd; return 1; }
int _fstat(int fd, struct stat *st)     { (void)fd; st->st_mode = S_IFCHR; return 0; }
int _getpid(void)                       { return 1; }
int _kill(int pid, int sig)             { (void)pid; (void)sig; errno = EINVAL; return -1; }
