/* win_windows.h -- single, consistent inclusion of the Win32 + Winsock headers
 * for the native Windows mosh client.
 *
 * Every translation unit that needs windows.h/winsock2.h must include THIS
 * header rather than the system headers directly, because <windows.h> pollutes
 * the global namespace with A/W macros that collide with mosh's own
 * identifiers. Most importantly it defines `DrawState` as `DrawStateA` (a real
 * Win32 USER API), which would otherwise rename Terminal::DrawState in some
 * translation units and break linking. We #undef the offenders after inclusion
 * so mosh code always sees its own names.
 *
 * winsock2.h must precede windows.h; this header guarantees that ordering. */
#ifndef MOSH_WIN_WINDOWS_H
#define MOSH_WIN_WINDOWS_H

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef NOGDI
#define NOGDI
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

/* Undo colliding macro/identifier pollution from windows.h. */
#ifdef DrawState
#undef DrawState
#endif
#ifdef small
#undef small
#endif
#ifdef ERROR
#undef ERROR
#endif
#ifdef interface
#undef interface
#endif

#endif /* _WIN32 */
#endif /* MOSH_WIN_WINDOWS_H */
