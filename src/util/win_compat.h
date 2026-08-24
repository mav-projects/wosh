/* win_compat.h -- small POSIX shims for the native Windows (MinGW) mosh client.
 *
 * Force-included on Windows builds (-include src/util/win_compat.h) so the
 * upstream sources see POSIX-ish declarations without per-file edits. Keep this
 * light: NO <windows.h>/<winsock2.h> here (those are pulled in only by the
 * translation units that actually need the Win32/Winsock APIs, to avoid
 * polluting the OS-agnostic core with windows.h macros). Only declarations that
 * are missing on MinGW and safe to apply to every translation unit belong here. */
#ifndef MOSH_WIN_COMPAT_H
#define MOSH_WIN_COMPAT_H

#ifdef _WIN32

#include <signal.h>
#include <wchar.h>

/* --- wcwidth() -----------------------------------------------------------
 * MinGW's CRT does not provide wcwidth(); mosh needs it in the terminal
 * emulator and prediction overlay. Provided by win/wcwidth.cc. wchar_t is
 * 16-bit on Windows, so this is BMP-scoped (see mosh-win-known-limitations). */
#ifdef __cplusplus
extern "C" {
#endif
int wcwidth( wchar_t wc );
#ifdef __cplusplus
}
#endif

/* --- struct winsize ------------------------------------------------------
 * Not defined on Windows (no <sys/ioctl.h>). The frontend uses ws_col/ws_row;
 * the Windows frontend fills these from GetConsoleScreenBufferInfo. */
#ifndef _WIN_HAVE_WINSIZE
#define _WIN_HAVE_WINSIZE 1
struct winsize
{
  unsigned short ws_row;
  unsigned short ws_col;
  unsigned short ws_xpixel;
  unsigned short ws_ypixel;
};
#endif

/* --- Signal numbers missing from MinGW <signal.h> ------------------------
 * MinGW defines SIGINT(2), SIGILL(4), SIGFPE(8), SIGSEGV(11), SIGTERM(15),
 * SIGBREAK(21), SIGABRT(22). The mosh event loop also references the following
 * (Linux-conventional numbers, chosen to avoid collisions and stay <= 64, the
 * Select signal-table bound). They never fire as real OS signals on Windows;
 * our Select synthesizes SIGWINCH (console resize) and SIGTERM/SIGINT (console
 * control events). */
#ifndef SIGHUP
#define SIGHUP 1
#endif
#ifndef SIGPIPE
#define SIGPIPE 13
#endif
#ifndef SIGCONT
#define SIGCONT 18
#endif
#ifndef SIGSTOP
#define SIGSTOP 19
#endif
#ifndef SIGTSTP
#define SIGTSTP 20
#endif
#ifndef SIGWINCH
#define SIGWINCH 28
#endif

/* --- unsetenv ------------------------------------------------------------
 * MinGW lacks unsetenv(). On Windows, setting a variable to "" removes it. */
#ifndef unsetenv
#define unsetenv( name ) _putenv_s( ( name ), "" )
#endif

#endif /* _WIN32 */
#endif /* MOSH_WIN_COMPAT_H */
