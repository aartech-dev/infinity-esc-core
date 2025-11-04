// Minimal newlib syscalls for bare-metal firmware.
// Goal: provide safe stubs to satisfy linker requirements without
// pretending I/O actually works. Unsupported ops return -1 and set errno=ENOSYS.
// Keep this file C (not C++).
//
// Place this in: examples/stm32_firmware/src/syscalls_stubs.c

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>

#ifndef USED
#define USED __attribute__((used))
#endif

// Some newlib configurations reference reentrant variants from <reent.h>.
// We avoid including <reent.h> to keep dependencies light and just forward-declare.
struct _reent;

// Common ENOSYS helper
static int enosys(void) {
  errno = ENOSYS;
  return -1;
}

// --- Basic POSIX-like syscalls (non-reentrant) -------------------------------

USED int _close(int fd) {
  (void)fd;
  return enosys();
}

USED int _fstat(int fd, struct stat *st) {
  (void)fd;
  if (st) {
    // Pretend it's a character device to keep some libc paths happy.
    st->st_mode = S_IFCHR;
  }
  return 0;
}

USED int _isatty(int fd) {
  (void)fd;
  return 1;
}

USED off_t _lseek(int fd, off_t offset, int whence) {
  (void)fd; (void)offset; (void)whence;
  return (off_t)enosys();
}

USED int _read(int fd, void *buf, size_t cnt) {
  (void)fd; (void)buf; (void)cnt;
  return enosys();
}

USED int _write(int fd, const void *buf, size_t cnt) {
  (void)fd; (void)buf; (void)cnt;
  return enosys();
}

USED int _open(const char *path, int flags, int mode) {
  (void)path; (void)flags; (void)mode;
  return enosys();
}

USED int _getpid(void) {
  return 1;
}

USED int _kill(int pid, int sig) {
  (void)pid; (void)sig;
  return enosys();
}

USED void _exit(int status) {
  (void)status;
  // Bare-metal: do not return.
  for (;;) { /* spin */ }
}

// gettimeofday: return "not available"
USED int _gettimeofday(struct timeval *tv, void *tz) {
  (void)tz;
  if (tv) {
    tv->tv_sec = 0;
    tv->tv_usec = 0;
  }
  // Indicate failure to avoid code thinking time is valid.
  return enosys();
}

// getentropy stubs (newlib may reference these)
USED int _getentropy(void *buf, size_t buflen) {
  (void)buf; (void)buflen;
  return enosys();
}

USED int _getentropy_r(struct _reent *r, void *buf, size_t buflen) {
  (void)r; (void)buf; (void)buflen;
  return enosys();
}

// --- Reentrant read/write/open variants (some newlib builds prefer these) ----

USED int _read_r(struct _reent *r, int fd, void *buf, size_t cnt) {
  (void)r;
  return _read(fd, buf, cnt);
}

USED int _write_r(struct _reent *r, int fd, const void *buf, size_t cnt) {
  (void)r;
  return _write(fd, buf, cnt);
}

USED int _open_r(struct _reent *r, const char *path, int flags, int mode) {
  (void)r;
  return _open(path, flags, mode);
}

USED off_t _lseek_r(struct _reent *r, int fd, off_t offset, int whence) {
  (void)r;
  return _lseek(fd, offset, whence);
}

USED int _close_r(struct _reent *r, int fd) {
  (void)r;
  return _close(fd);
}

USED int _fstat_r(struct _reent *r, int fd, struct stat *st) {
  (void)r;
  return _fstat(fd, st);
}

USED int _isatty_r(struct _reent *r, int fd) {
  (void)r;
  return _isatty(fd);
}

// --- Weak sleep/usleep to satisfy potential libstdc++ references -------------

__attribute__((weak)) unsigned int sleep(unsigned int seconds) {
  (void)seconds;
  return 0;
}

__attribute__((weak)) int usleep(useconds_t usec) {
  (void)usec;
  return 0;
}

// --- Minimal heap stub in case _sbrk is referenced ---------------------------
// Linker script should define _end; we advance a simple heap pointer.
// NOTE: this is a naive implementation suitable only as a stub.

extern char _end; // Provided by linker if present
static char *heap_end;

USED void * _sbrk(ptrdiff_t incr) {
  if (!heap_end) {
    heap_end = &_end;
  }
  char *prev = heap_end;
  heap_end += incr;
  return (void *)prev;
}
