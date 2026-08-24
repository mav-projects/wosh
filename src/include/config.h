/* src/include/config.h -- hand-written for the native Windows (MinGW-w64) port.
 *
 * The upstream config.h is produced by autoconf's ./configure, which cannot run
 * cleanly on Windows (it hard-requires termios.h, sys/socket.h, netinet/in.h,
 * langinfo.h, ... none of which exist on MinGW -- Winsock/Console replace them).
 * This file encodes the equivalent feature set for MinGW-w64 + Winsock2 by hand.
 *
 * Only the mosh CLIENT is built on Windows; server-only knobs (forkpty, utempter,
 * curses/terminfo) are intentionally left undefined.
 */
#ifndef MOSH_WIN_CONFIG_H
#define MOSH_WIN_CONFIG_H

/* ---- Package identification ---------------------------------------------- */
#define PACKAGE "mosh"
#define PACKAGE_NAME "mosh"
#define PACKAGE_TARNAME "mosh"
#define PACKAGE_VERSION "1.4.0"
#define PACKAGE_STRING "mosh 1.4.0"
#define PACKAGE_BUGREPORT "mosh-devel@mit.edu"
#define PACKAGE_URL ""
#define VERSION "1.4.0"
#define STDC_HEADERS 1

/* ---- Headers present in MinGW-w64 ---------------------------------------- */
#define HAVE_FCNTL_H 1
#define HAVE_LIMITS_H 1
#define HAVE_LOCALE_H 1
#define HAVE_STDDEF_H 1
#define HAVE_STDINT_H 1
#define HAVE_STDIO_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRINGS_H 1
#define HAVE_STRING_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TIME_H 1
#define HAVE_SYS_TYPES_H 1
#define HAVE_UNISTD_H 1
#define HAVE_WCHAR_H 1
#define HAVE_WCTYPE_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_MEMORY 1

/* Deliberately NOT defined (absent on MinGW; Winsock/Console substitute):
 *   HAVE_LANGINFO_H, HAVE_TERMIOS_H, HAVE_TERMIO_H, HAVE_SYS_IOCTL_H,
 *   HAVE_NETINET_IN_H, HAVE_SYS_SOCKET_H, HAVE_NETDB_H, HAVE_SYS_UIO_H,
 *   HAVE_SYS_RESOURCE_H, HAVE_SYS_RANDOM_H, HAVE_UTMPX_H, HAVE_PATHS_H,
 *   HAVE_PTY_H, HAVE_UTIL_H, HAVE_LIBUTIL_H, HAVE_ENDIAN_H, HAVE_SYS_ENDIAN_H,
 *   HAVE_SYSLOG_H, HAVE_COMMONCRYPTO_COMMONCRYPTO_H
 */

/* ---- Library functions --------------------------------------------------- */
/* MinGW-w64 provides clock_gettime(CLOCK_MONOTONIC) via libwinpthread
 * (QueryPerformanceCounter-backed) and gettimeofday via <sys/time.h>. */
#define HAVE_CLOCK_GETTIME 1
#define HAVE_GETTIMEOFDAY 1

/* Deliberately NOT defined (no MinGW equivalent; handled by Windows shims):
 *   HAVE_CFMAKERAW, HAVE_PSELECT, HAVE_GETENTROPY, HAVE_GETRANDOM,
 *   HAVE_POSIX_MEMALIGN, HAVE_PLEDGE, HAVE_FORKPTY, HAVE_MACH_ABSOLUTE_TIME
 * prng.h therefore takes its /dev/urandom branch, which we override for _WIN32
 * with BCryptGenRandom.
 */

/* ---- Compiler / language features ---------------------------------------- */
#define HAVE_CXX17 1
#define HAVE_STD_SHARED_PTR 1
#define HAVE_UINTPTR_T 1

/* gcc/clang builtins used by the crypto + terminal code. */
#define HAVE_DECL___BUILTIN_CTZ 1
#define HAVE_DECL___BUILTIN_BSWAP64 1

/* No BSD/glibc endian helpers on MinGW -> byteorder.h uses its portable,
 * endianness-correct fallback (correct on little-endian x86-64). */
#define HAVE_DECL_BE64TOH 0
#define HAVE_DECL_BETOH64 0
#define HAVE_DECL_BSWAP64 0
#define HAVE_DECL_FFS 0

/* ---- Crypto backend ------------------------------------------------------ */
/* Internal OCB (ocb_internal.cc) + OpenSSL AES primitive (AES_encrypt). */
#define USE_OPENSSL_AES 1

/* ---- Misc ---------------------------------------------------------------- */
#ifndef restrict
#define restrict __restrict__
#endif

#endif /* MOSH_WIN_CONFIG_H */
