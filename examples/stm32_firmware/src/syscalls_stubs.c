// Minimal newlib syscalls for bare-metal firmware.
// Goal: provide weak, non-crashing stubs to silence linker warnings.
// Return ENOSYS on unsupported operations.

#include <sys/stat.h>
#include <sys/time.h>
#include <sys/unistd.h>
#include <errno.h>
#include <stdint.h>
#include <stddef.h>

#ifndef USED
#define USED __attribute__((used))
#endif

static int enosys(void) {
  errno = ENOSYS;
  return -1;
}

USED int _close(int fd)                        { (void)fd; return enosys(); }
USED int _fstat(int fd, struct stat* st)      { (void)fd; if (st) { st->st_mode = S_IFCHR; } return 0; }
USED int _isatty(int fd)                      { (void)fd; return 1; }
USED int _lseek(int fd, int ptr, int dir)     { (void)fd; (void)ptr; (void)dir; return enosys(); }
USED int _read(int fd, void* buf, size_t cnt) { (void)fd; (void)buf; (void)cnt; return 0; }
USED int _write(int fd, const void* buf, size_t cnt) { (void)fd; (void)buf; return (int)cnt; }
USED int _getpid(void)                        { return 1; }
USED int _kill(int pid, int sig)              { (void)pid; (void)sig; return enosys(); }
USED void _exit(int status)                   { (void)status; for(;;) {} }

USED int _gettimeofday(struct timeval* tv, void* tz) {
  (void)tz;
  if (tv) { tv->tv_sec = 0; tv->tv_usec = 0; }
  return 0;
}

// open/open_r stubs
USED int _open(const char* path, int flags, int mode) {
  (void)path; (void)flags; (void)mode; return enosys();
}
struct _reent; // forward
USED int _open_r(struct _reent* r, const char* path, int flags, int mode) {
  (void)r; (void)path; (void)flags; (void)mode; return enosys();
}

// getentropy / getentropy_r stubs (newlib may pull these in)
USED int _getentropy(void* buf, size_t buflen) {
  (void)buf; (void)buflen; return enosys();
}
USED int _getentropy_r(struct _reent* r, void* buf, size_t buflen) {
  (void)r; (void)buf; (void)buflen; return enosys();
}

// sleep/usleep weak stubs to satisfy potential references
__attribute__((weak)) unsigned int sleep(unsigned int seconds) { (void)seconds; return 0; }
__attribute__((weak)) int usleep(useconds_t usec) { (void)usec; return 0; }

// Minimal heap stub in case _sbrk gets referenced.
extern char _end; // defined by linker script if present
static char* heap_end;
USED void* _sbrk(ptrdiff_t incr) {
  if (!heap_end) heap_end = &_end;
  char* prev = heap_end;
  heap_end += incr;
  return prev;
}
