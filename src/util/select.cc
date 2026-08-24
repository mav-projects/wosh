/*
    Mosh: the mobile shell
    Copyright 2012 Keith Winstein

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.

    In addition, as a special exception, the copyright holders give
    permission to link the code of portions of this program with the
    OpenSSL library under certain conditions as described in each
    individual source file, and distribute linked combinations including
    the two.

    You must obey the GNU General Public License in all respects for all
    of the code used other than OpenSSL. If you modify file(s) with this
    exception, you may extend this exception to your version of the
    file(s), but you are not obligated to do so. If you do not wish to do
    so, delete this exception statement from your version. If you delete
    this exception statement from all source files in the program, then
    also delete it here.
*/

#ifdef _WIN32

#include "src/util/win_windows.h"

#include <vector>

#include "src/util/select.h"
#include "src/util/timestamp.h"

unsigned int Select::verbose = 0;
bool Select::ctrl_handler_installed = false;

Select::Select()
{
  clear_got_signal();
}

Select& Select::get_instance( void )
{
  static Select instance;
  return instance;
}

void Select::deliver_signal( int signum )
{
  if ( signum >= 0 && signum <= MAX_SIGNAL_NUMBER ) {
    get_instance().got_signal[signum] = 1;
  }
}

static BOOL WINAPI console_ctrl_handler( DWORD type )
{
  switch ( type ) {
    case CTRL_C_EVENT:
    case CTRL_BREAK_EVENT:
      /* In raw mode these normally arrive as key events (byte 0x03); handle
         here as SIGINT for the rare cases they don't. */
      Select::deliver_signal( SIGINT );
      return TRUE;
    case CTRL_CLOSE_EVENT:
    case CTRL_LOGOFF_EVENT:
    case CTRL_SHUTDOWN_EVENT:
      Select::deliver_signal( SIGTERM );
      return TRUE;
    default:
      return FALSE;
  }
}

void Select::add_signal( int )
{
  /* On Windows we do not register per-signal handlers; SIGWINCH is synthesized
     from console resize events in select(), and SIGINT/SIGTERM come from the
     console control handler installed here (once). */
  if ( !ctrl_handler_installed ) {
    SetConsoleCtrlHandler( console_ctrl_handler, TRUE );
    ctrl_handler_installed = true;
  }
}

/* Append a Unicode code point (BMP; <= 0xFFFF) as UTF-8. */
static void append_utf8( std::string& out, unsigned int cp )
{
  if ( cp < 0x80 ) {
    out.push_back( static_cast<char>( cp ) );
  } else if ( cp < 0x800 ) {
    out.push_back( static_cast<char>( 0xC0 | ( cp >> 6 ) ) );
    out.push_back( static_cast<char>( 0x80 | ( cp & 0x3F ) ) );
  } else {
    out.push_back( static_cast<char>( 0xE0 | ( cp >> 12 ) ) );
    out.push_back( static_cast<char>( 0x80 | ( ( cp >> 6 ) & 0x3F ) ) );
    out.push_back( static_cast<char>( 0x80 | ( cp & 0x3F ) ) );
  }
}

/* Translate one key-down INPUT_RECORD into the VT/UTF-8 bytes a Unix terminal
   in raw mode would deliver, and append (repeat-count times) to out. */
static void translate_key( const KEY_EVENT_RECORD& k, std::string& out )
{
  const WORD vk = k.wVirtualKeyCode;
  const DWORD cks = k.dwControlKeyState;
  const wchar_t uc = k.uChar.UnicodeChar;

  const bool alt = ( cks & ( LEFT_ALT_PRESSED | RIGHT_ALT_PRESSED ) ) != 0;
  /* AltGr shows up as RIGHT_ALT + LEFT_CTRL and produces real characters; it
     must not be treated as a Meta prefix. */
  const bool altgr = ( cks & RIGHT_ALT_PRESSED ) && ( cks & LEFT_CTRL_PRESSED );
  const bool meta = alt && !altgr;

  /* Ignore standalone modifier / lock keys. */
  switch ( vk ) {
    case VK_SHIFT:
    case VK_CONTROL:
    case VK_MENU:
    case VK_CAPITAL:
    case VK_NUMLOCK:
    case VK_SCROLL:
    case VK_LWIN:
    case VK_RWIN:
    case VK_APPS:
      return;
    default:
      break;
  }

  std::string piece;

  const char* seq = NULL;
  switch ( vk ) {
    case VK_UP:
      seq = "\x1b[A";
      break;
    case VK_DOWN:
      seq = "\x1b[B";
      break;
    case VK_RIGHT:
      seq = "\x1b[C";
      break;
    case VK_LEFT:
      seq = "\x1b[D";
      break;
    case VK_HOME:
      seq = "\x1b[H";
      break;
    case VK_END:
      seq = "\x1b[F";
      break;
    case VK_PRIOR:
      seq = "\x1b[5~";
      break;
    case VK_NEXT:
      seq = "\x1b[6~";
      break;
    case VK_INSERT:
      seq = "\x1b[2~";
      break;
    case VK_DELETE:
      seq = "\x1b[3~";
      break;
    case VK_F1:
      seq = "\x1bOP";
      break;
    case VK_F2:
      seq = "\x1bOQ";
      break;
    case VK_F3:
      seq = "\x1bOR";
      break;
    case VK_F4:
      seq = "\x1bOS";
      break;
    case VK_F5:
      seq = "\x1b[15~";
      break;
    case VK_F6:
      seq = "\x1b[17~";
      break;
    case VK_F7:
      seq = "\x1b[18~";
      break;
    case VK_F8:
      seq = "\x1b[19~";
      break;
    case VK_F9:
      seq = "\x1b[20~";
      break;
    case VK_F10:
      seq = "\x1b[21~";
      break;
    case VK_F11:
      seq = "\x1b[23~";
      break;
    case VK_F12:
      seq = "\x1b[24~";
      break;
    case VK_BACK:
      /* Unix terminals overwhelmingly send DEL (0x7f) for Backspace. */
      piece = "\x7f";
      break;
    default:
      break;
  }

  if ( !piece.empty() ) {
    /* already resolved (e.g. Backspace) */
  } else if ( seq ) {
    if ( meta ) {
      piece.push_back( '\x1b' );
    }
    piece.append( seq );
  } else if ( uc != 0 ) {
    unsigned int cp = static_cast<unsigned int>( static_cast<unsigned short>( uc ) );
    if ( cp >= 0xD800 && cp <= 0xDFFF ) {
      return; /* lone surrogate: astral plane unsupported (16-bit wchar_t) */
    }
    if ( meta && cp < 0x80 ) {
      piece.push_back( '\x1b' );
    }
    append_utf8( piece, cp );
  } else {
    return; /* nothing printable */
  }

  int repeat = k.wRepeatCount > 0 ? k.wRepeatCount : 1;
  for ( int r = 0; r < repeat; r++ ) {
    out += piece;
  }
}

void Select::drain_console( void* h )
{
  HANDLE hIn = reinterpret_cast<HANDLE>( h );
  DWORD avail = 0;
  while ( GetNumberOfConsoleInputEvents( hIn, &avail ) && avail > 0 ) {
    INPUT_RECORD recs[128];
    DWORD to_read = avail < 128 ? avail : 128;
    DWORD nread = 0;
    if ( !ReadConsoleInputW( hIn, recs, to_read, &nread ) || nread == 0 ) {
      break;
    }
    for ( DWORD i = 0; i < nread; i++ ) {
      if ( recs[i].EventType == KEY_EVENT && recs[i].Event.KeyEvent.bKeyDown ) {
        translate_key( recs[i].Event.KeyEvent, console_buf_ );
      } else if ( recs[i].EventType == WINDOW_BUFFER_SIZE_EVENT ) {
        got_signal[SIGWINCH] = 1;
      }
    }
  }
}

size_t Select::read_console_input( char* buf, size_t len )
{
  size_t n = console_buf_.size() < len ? console_buf_.size() : len;
  if ( n > 0 ) {
    memcpy( buf, console_buf_.data(), n );
    console_buf_.erase( 0, n );
  }
  return n;
}

int Select::select( int timeout )
{
  readable_.clear();
  clear_got_signal();

  HANDLE hIn = GetStdHandle( STD_INPUT_HANDLE );

  std::vector<HANDLE> handles;
  std::vector<int> handle_fd;
  std::vector<WSAEVENT> sock_events; /* parallel to socket handles, for cleanup */
  std::vector<SOCKET> sock_of;

  for ( size_t i = 0; i < fds_.size(); i++ ) {
    int fd = fds_[i];
    if ( fd == 0 ) {
      handles.push_back( hIn );
      handle_fd.push_back( 0 );
    } else {
      SOCKET s = static_cast<SOCKET>( fd );
      WSAEVENT ev = WSACreateEvent();
      if ( ev == WSA_INVALID_EVENT ) {
        continue;
      }
      WSAEventSelect( s, ev, FD_READ | FD_CLOSE );
      handles.push_back( ev );
      handle_fd.push_back( fd );
      sock_events.push_back( ev );
      sock_of.push_back( s );
    }
  }

  /* If translated console bytes are already buffered, don't block. */
  bool have_pending_input = !console_buf_.empty();

  DWORD wait = ( timeout < 0 ) ? INFINITE : static_cast<DWORD>( timeout );
  if ( have_pending_input ) {
    wait = 0;
  }

  if ( !handles.empty() ) {
    DWORD count = static_cast<DWORD>( handles.size() );
    if ( count > MAXIMUM_WAIT_OBJECTS ) {
      count = MAXIMUM_WAIT_OBJECTS;
    }
    WaitForMultipleObjects( count, handles.data(), FALSE, wait );

    /* WaitForMultipleObjects reports only the first signaled handle; probe
       each individually so we don't miss concurrently-ready sockets. */
    for ( size_t i = 0; i < handles.size(); i++ ) {
      if ( WaitForSingleObject( handles[i], 0 ) == WAIT_OBJECT_0 ) {
        int fd = handle_fd[i];
        if ( fd == 0 ) {
          drain_console( hIn );
        } else {
          WSANETWORKEVENTS ne;
          if ( WSAEnumNetworkEvents( static_cast<SOCKET>( fd ), handles[i], &ne ) == 0 ) {
            if ( ne.lNetworkEvents & ( FD_READ | FD_CLOSE ) ) {
              readable_.insert( fd );
            }
          }
        }
      }
    }
  } else if ( wait > 0 ) {
    Sleep( wait );
  }

  /* Clean up per-call socket event associations. */
  for ( size_t i = 0; i < sock_events.size(); i++ ) {
    WSAEventSelect( sock_of[i], NULL, 0 );
    WSACloseEvent( sock_events[i] );
  }

  if ( !console_buf_.empty() ) {
    readable_.insert( 0 );
  }

  freeze_timestamp();

  return static_cast<int>( readable_.size() );
}

#else /* !_WIN32 : original POSIX statics + handler */

#include "src/util/select.h"

fd_set Select::dummy_fd_set;

sigset_t Select::dummy_sigset;

unsigned int Select::verbose = 0;

void Select::handle_signal( int signum )
{
  fatal_assert( signum >= 0 );
  fatal_assert( signum <= MAX_SIGNAL_NUMBER );

  Select& sel = get_instance();
  sel.got_signal[signum] = 1;
}

#endif /* _WIN32 */
