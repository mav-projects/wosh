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

#include <cstdio>
#include <cstring>

#ifdef _WIN32
#include "src/util/win_windows.h"
#include <io.h>
#else
#include <unistd.h>
#endif

#include "src/util/swrite.h"

#ifdef _WIN32
/* Write raw bytes to the Windows handle underlying fd, bypassing the CRT's
   text-mode CRLF translation so VT escape sequences and UTF-8 pass through
   unmodified. fd 1/2 map to the std handles; others via _get_osfhandle. With
   ENABLE_VIRTUAL_TERMINAL_PROCESSING enabled on the output handle (done by the
   frontend), WriteFile'd escape sequences are interpreted by the console. */
int swrite( int fd, const char* str, ssize_t len )
{
  HANDLE h;
  if ( fd == 1 ) {
    h = GetStdHandle( STD_OUTPUT_HANDLE );
  } else if ( fd == 2 ) {
    h = GetStdHandle( STD_ERROR_HANDLE );
  } else {
    h = reinterpret_cast<HANDLE>( _get_osfhandle( fd ) );
  }
  if ( h == INVALID_HANDLE_VALUE || h == NULL ) {
    return -1;
  }

  DWORD total = 0;
  DWORD to_write = ( len >= 0 ) ? static_cast<DWORD>( len ) : static_cast<DWORD>( strlen( str ) );
  while ( total < to_write ) {
    DWORD written = 0;
    if ( !WriteFile( h, str + total, to_write - total, &written, NULL ) || written == 0 ) {
      fprintf( stderr, "WriteFile failed\n" );
      return -1;
    }
    total += written;
  }
  return 0;
}
#else
int swrite( int fd, const char* str, ssize_t len )
{
  ssize_t total_bytes_written = 0;
  ssize_t bytes_to_write = ( len >= 0 ) ? len : (ssize_t)strlen( str );
  while ( total_bytes_written < bytes_to_write ) {
    ssize_t bytes_written = write( fd, str + total_bytes_written, bytes_to_write - total_bytes_written );
    if ( bytes_written <= 0 ) {
      perror( "write" );
      return -1;
    }
    total_bytes_written += bytes_written;
  }

  return 0;
}
#endif
