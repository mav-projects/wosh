# mosh for Windows (native, single-exe client)

A native Windows port of the **mosh (mobile shell) client** — no WSL, no Cygwin,
no PowerShell wrapper. Connects to a standard `mosh-server` on any Linux/Unix
host and integrates with Windows Terminal.

**`mosh.exe` is a single, fully static, portable binary** (~11 MB). It imports
only core Windows system DLLs, so you can drop it on any Windows 10 (1809+) / 11
machine and run it — nothing to install.

## Usage
Open **Windows Terminal** (or any VT-capable console) and run:

```powershell
mosh you@host
```

`mosh.exe` SSHes in (using your existing `ssh` config, keys, and agent), starts
`mosh-server`, and takes over the session over UDP — all in the one process.

Options:
```
mosh --predict always you@host          # local-echo prediction mode
mosh you@host -- tmux new -A -s main     # run a remote command
mosh --server /opt/bin/mosh-server you@host
mosh -v you@host                         # verbose
```

To quit the session: **Ctrl-^** then **.** (as upstream).

Advanced / manual (connect to an already-running server):
```powershell
$env:MOSH_KEY="<key>"; mosh <ip> <port>
```

## Requirements
- Windows 10 1809+ (for the VT console; **Windows Terminal** recommended)
- OpenSSH client (`ssh.exe`) — ships with Windows 10/11 by default
- A remote host with `mosh-server` installed (`apt install mosh` / `dnf install mosh`)

## Building
From an **MSYS2 MINGW64** shell:
```bash
pacman -S --needed mingw-w64-x86_64-gcc mingw-w64-x86_64-protobuf \
                   mingw-w64-x86_64-zlib mingw-w64-x86_64-openssl
bash win/build.sh      # -> win/mosh.exe
```
The build bypasses autotools (a hand-written `src/include/config.h`), links
`protobuf-lite` + OpenSSL + zlib statically, and produces one self-contained exe.

## Notes / current limitations
- **BMP-correct** Unicode: Windows `wchar_t` is 16-bit, so astral-plane
  characters (emoji, CJK Ext-B) aren't fully supported yet. Shells, editors,
  code, and BMP CJK render correctly.
- No job-control suspend (Ctrl-Z) — Windows has no equivalent.
- ECN congestion signaling is omitted (no clean Winsock `recvmsg` ancillary
  path); mosh degrades gracefully without it.
- Only the **client** is ported; running a mosh *server* on Windows is out of scope.

## Files
- `build.sh` — builds `win/mosh.exe`
- `wcwidth.cc` — bundled `wcwidth()` for MinGW
- The `_WIN32` additions across `src/` (see `src/util/win_compat.h`,
  `src/util/win_windows.h`, `src/include/config.h`) are the port itself.
