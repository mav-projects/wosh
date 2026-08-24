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

#include "src/include/config.h"
#include "src/include/version.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#ifdef _WIN32
#include "src/util/win_windows.h"
#include <getopt.h> /* MinGW-w64 provides getopt/optarg/optind here */
#else
#include <unistd.h>
#endif

#include "src/crypto/crypto.h"
#include "src/util/fatal_assert.h"
#include "src/util/locale_utils.h"
#include "stmclient.h"

#ifndef _WIN32
/* These need to be included last because of conflicting defines. */
/*
 * stmclient.h includes termios.h, and that will break termio/termios pull in on Solaris.
 * The solution is to include termio.h also.
 * But Mac OS X doesn't have termio.h, so this needs a guard.
 */
#ifdef HAVE_TERMIO_H
#include <termio.h>
#endif

#if defined HAVE_NCURSESW_CURSES_H
#include <ncursesw/curses.h>
#include <ncursesw/term.h>
#elif defined HAVE_NCURSESW_H
#include <ncursesw.h>
#include <term.h>
#elif defined HAVE_NCURSES_CURSES_H
#include <ncurses/curses.h>
#include <ncurses/term.h>
#elif defined HAVE_NCURSES_H
#include <ncurses.h>
#include <term.h>
#elif defined HAVE_CURSES_H
#include <curses.h>
#include <term.h>
#else
#error "SysV or X/Open-compatible Curses header file required"
#endif
#endif /* _WIN32 */

static void print_version( FILE* file )
{
  fputs( "mosh-client (" PACKAGE_STRING ") [build " BUILD_VERSION "]\n"
         "Copyright 2012 Keith Winstein <mosh-devel@mit.edu>\n"
         "License GPLv3+: GNU GPL version 3 or later <http://gnu.org/licenses/gpl.html>.\n"
         "This is free software: you are free to change and redistribute it.\n"
         "There is NO WARRANTY, to the extent permitted by law.\n",
         file );
}

static void print_usage( FILE* file, const char* argv0 )
{
  print_version( file );
#ifdef _WIN32
  fprintf( file,
           "\nUsage: %s [options] [user@]host [-- command ...]\n"
           "\n"
           "Options:\n"
           "  --predict adaptive|always|never|experimental   local-echo prediction\n"
           "  --server PATH                                   remote mosh-server command\n"
           "  -v                                              verbose\n"
           "\n"
           "SSHes into the host (using your ssh config/keys), starts mosh-server, and\n"
           "takes over the session over UDP.\n"
           "\n"
           "Advanced (raw client; expects MOSH_KEY in the environment):\n"
           "       %s IP PORT\n",
           argv0,
           argv0 );
#else
  fprintf( file,
           "\nUsage: %s [-# 'ARGS'] IP PORT\n"
           "       %s -c\n",
           argv0,
           argv0 );
#endif
}

static void print_colorcount( void )
{
#ifdef _WIN32
  /* No terminfo on Windows; the target (Windows Terminal / VT console)
     supports at least 256 colors. */
  printf( "256\n" );
#else
  /* check colors */
  setupterm( (char*)0, 1, (int*)0 );

  char colors_name[] = "colors";
  int color_val = tigetnum( colors_name );
  if ( color_val == -2 ) {
    fprintf( stderr, "Invalid terminfo numeric capability: %s\n", colors_name );
  }

  printf( "%d\n", color_val );
#endif
}

/* Run the client once we have ip / port and MOSH_KEY in the environment. */
static int run_client( const char* ip,
                       const char* desired_port,
                       const char* predict_mode,
                       const char* predict_overwrite,
                       unsigned int verbose )
{
  char* env_key = getenv( "MOSH_KEY" );
  if ( env_key == NULL ) {
    fputs( "MOSH_KEY environment variable not found.\n", stderr );
    return 1;
  }

  std::string key( env_key );

  if ( unsetenv( "MOSH_KEY" ) < 0 ) {
    perror( "unsetenv" );
    return 1;
  }

  /* Adopt native locale */
  set_native_locale();

  bool success = false;
  try {
    STMClient client( ip, desired_port, key.c_str(), predict_mode, verbose, predict_overwrite );
    client.init();

    try {
      success = client.main();
    } catch ( ... ) {
      client.shutdown();
      throw;
    }

    client.shutdown();
  } catch ( const Network::NetworkException& e ) {
    fprintf( stderr, "Network exception: %s\r\n", e.what() );
    success = false;
  } catch ( const Crypto::CryptoException& e ) {
    fprintf( stderr, "Crypto exception: %s\r\n", e.what() );
    success = false;
  } catch ( const std::exception& e ) {
    fprintf( stderr, "Error: %s\r\n", e.what() );
    success = false;
  }

  printf( "[mosh is exiting.]\n" );

  return !success;
}

#ifdef _WIN32
/* ==========================================================================
 * Single-binary launcher: SSH into the host, start mosh-server, scrape the
 * one-time key + UDP port, then run the client in-process. Folds the upstream
 * `mosh` wrapper into this one exe, so `mosh [user@]host` is all that's needed.
 * ========================================================================== */

/* Run `ssh <dest> "<remoteCmd>"`, capturing the child's stdout into `out`. We
   leave stderr and stdin attached to our console so ssh can print its banner
   and prompt for a passphrase / host-key confirmation when needed (only stdout,
   which carries the MOSH CONNECT line, is redirected). */
static bool run_ssh_capture( const std::string& dest, const std::string& remoteCmd, std::string& out )
{
  SECURITY_ATTRIBUTES sa;
  sa.nLength = sizeof( sa );
  sa.bInheritHandle = TRUE;
  sa.lpSecurityDescriptor = NULL;

  HANDLE rd = NULL, wr = NULL;
  if ( !CreatePipe( &rd, &wr, &sa, 0 ) ) {
    return false;
  }
  SetHandleInformation( rd, HANDLE_FLAG_INHERIT, 0 );

  STARTUPINFOA si;
  ZeroMemory( &si, sizeof( si ) );
  si.cb = sizeof( si );
  si.dwFlags = STARTF_USESTDHANDLES;
  si.hStdOutput = wr;
  si.hStdError = GetStdHandle( STD_ERROR_HANDLE );
  si.hStdInput = GetStdHandle( STD_INPUT_HANDLE );

  /* remoteCmd contains no double-quotes, so wrapping it in "" makes ssh receive
     it as a single argument to hand to the remote shell. */
  std::string cmd = "ssh " + dest + " \"" + remoteCmd + "\"";
  std::vector<char> cmdbuf( cmd.begin(), cmd.end() );
  cmdbuf.push_back( '\0' );

  PROCESS_INFORMATION pi;
  ZeroMemory( &pi, sizeof( pi ) );

  BOOL ok = CreateProcessA( NULL, cmdbuf.data(), NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi );
  CloseHandle( wr ); /* parent must close its write end to see EOF on read */
  if ( !ok ) {
    CloseHandle( rd );
    fprintf( stderr, "mosh: could not launch ssh (is the OpenSSH client installed and on PATH?)\n" );
    return false;
  }

  char buf[4096];
  DWORD n = 0;
  while ( ReadFile( rd, buf, sizeof( buf ), &n, NULL ) && n > 0 ) {
    out.append( buf, n );
  }
  CloseHandle( rd );
  WaitForSingleObject( pi.hProcess, INFINITE );
  CloseHandle( pi.hProcess );
  CloseHandle( pi.hThread );
  return true;
}

static std::string host_of( const std::string& dest )
{
  size_t at = dest.find( '@' );
  return ( at == std::string::npos ) ? dest : dest.substr( at + 1 );
}

static int win_launcher( int argc, char* argv[], unsigned int verbose )
{
  std::string dest, mosh_server = "mosh-server", predict;
  std::vector<std::string> remote_command;
  bool saw_dashdash = false;

  for ( int i = 1; i < argc; i++ ) {
    std::string a = argv[i];
    if ( saw_dashdash ) {
      remote_command.push_back( a );
    } else if ( a == "--" ) {
      saw_dashdash = true;
    } else if ( a == "-v" ) {
      verbose++;
    } else if ( a == "--predict" && i + 1 < argc ) {
      predict = argv[++i];
    } else if ( a == "--server" && i + 1 < argc ) {
      mosh_server = argv[++i];
    } else if ( !a.empty() && a[0] == '-' ) {
      fprintf( stderr, "mosh: unknown option %s\n", a.c_str() );
      print_usage( stderr, argv[0] );
      return 1;
    } else if ( dest.empty() ) {
      dest = a;
    } else {
      remote_command.push_back( a );
    }
  }

  if ( dest.empty() ) {
    print_usage( stderr, argv[0] );
    return 1;
  }

  /* Remote bootstrap: echo SSH_CONNECTION (3rd field = server IP that
     mosh-server -s binds to), then start the server. */
  const char* lang = getenv( "LANG" );
  std::string locale = lang ? lang : "en_US.UTF-8";
  std::string remote = "echo MOSHIP $SSH_CONNECTION; " + mosh_server + " new -s -c 256 -l LANG=" + locale;
  if ( !remote_command.empty() ) {
    remote += " --";
    for ( size_t i = 0; i < remote_command.size(); i++ ) {
      remote += " " + remote_command[i];
    }
  }

  fprintf( stderr, "[mosh] starting mosh-server on %s ...\n", dest.c_str() );

  std::string out;
  if ( !run_ssh_capture( dest, remote, out ) ) {
    return 1;
  }

  size_t cpos = out.find( "MOSH CONNECT " );
  if ( cpos == std::string::npos ) {
    fprintf( stderr,
             "\nmosh: did not get a 'MOSH CONNECT' response from the server.\n"
             "Is mosh-server installed on %s?\n",
             dest.c_str() );
    return 1;
  }

  int portnum = 0;
  char keybuf[256] = { 0 };
  if ( sscanf( out.c_str() + cpos, "MOSH CONNECT %d %255s", &portnum, keybuf ) != 2 ) {
    fprintf( stderr, "mosh: could not parse the MOSH CONNECT line.\n" );
    return 1;
  }

  std::string ip;
  size_t ippos = out.find( "MOSHIP " );
  if ( ippos != std::string::npos ) {
    char cip[128] = { 0 }, cport[64] = { 0 }, sip[128] = { 0 };
    if ( sscanf( out.c_str() + ippos, "MOSHIP %127s %63s %127s", cip, cport, sip ) == 3 ) {
      ip = sip;
    }
  }
  if ( ip.empty() ) {
    ip = host_of( dest );
  }

  char portstr[16];
  snprintf( portstr, sizeof portstr, "%d", portnum );

  _putenv_s( "MOSH_KEY", keybuf );

  fprintf( stderr, "[mosh] connecting to %s:%s (UDP) ...\n", ip.c_str(), portstr );

  return run_client( ip.c_str(), portstr, predict.empty() ? NULL : predict.c_str(), NULL, verbose );
}
#endif /* _WIN32 */

int main( int argc, char* argv[] )
{
  unsigned int verbose = 0;
  /* For security, make sure we don't dump core */
  Crypto::disable_dumping_core();

#ifdef _WIN32
  /* Initialize Winsock before any socket use. */
  WSADATA wsadata;
  if ( WSAStartup( MAKEWORD( 2, 2 ), &wsadata ) != 0 ) {
    fputs( "WSAStartup failed.\n", stderr );
    exit( 1 );
  }
#endif

  /* Detect edge case */
  fatal_assert( argc > 0 );

  /* Global flags handled in any mode. */
  for ( int i = 1; i < argc; i++ ) {
    if ( 0 == strcmp( argv[i], "--help" ) ) {
      print_usage( stdout, argv[0] );
      exit( 0 );
    }
    if ( 0 == strcmp( argv[i], "--version" ) ) {
      print_version( stdout );
      exit( 0 );
    }
    if ( 0 == strcmp( argv[i], "-c" ) ) {
      print_colorcount();
      exit( 0 );
    }
  }

#ifdef _WIN32
  /* Single-binary design: no MOSH_KEY in the environment means we were invoked
     as `mosh [user@]host [...]` -> act as the launcher. When MOSH_KEY *is* set
     (including the launcher's own in-process call) we fall through to the raw
     client path below. */
  if ( getenv( "MOSH_KEY" ) == NULL ) {
    return win_launcher( argc, argv, verbose );
  }
#endif

  /* ---- raw client mode: `mosh IP PORT` with MOSH_KEY in the environment --- */
  int opt;
  while ( ( opt = getopt( argc, argv, "#:cv" ) ) != -1 ) {
    switch ( opt ) {
      case '#':
        // Ignore the original arguments to mosh wrapper
        break;
      case 'c':
        print_colorcount();
        exit( 0 );
        break;
      case 'v':
        verbose++;
        break;
      default:
        print_usage( stderr, argv[0] );
        exit( 1 );
        break;
    }
  }

  if ( argc - optind != 2 ) {
    print_usage( stderr, argv[0] );
    exit( 1 );
  }

  char* ip = argv[optind];
  char* desired_port = argv[optind + 1];

  /* Sanity-check arguments */
  if ( desired_port && ( strspn( desired_port, "0123456789" ) != strlen( desired_port ) ) ) {
    fprintf( stderr, "%s: Bad UDP port (%s)\n\n", argv[0], desired_port );
    print_usage( stderr, argv[0] );
    exit( 1 );
  }

  char* predict_mode = getenv( "MOSH_PREDICTION_DISPLAY" );
  char* predict_overwrite = getenv( "MOSH_PREDICTION_OVERWRITE" );

  return run_client( ip, desired_port, predict_mode, predict_overwrite, verbose );
}
