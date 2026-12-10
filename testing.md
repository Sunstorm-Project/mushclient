# Solaris 7 SPARC testing

## 1.0.0

The first-release test record reports a clean installation under 8-bit CDE on Solaris 7 SPARC. It covers package integrity, runtime linking, and a loopback session with Telnet, Lua, MSP and miniwindows. The tested release package has SHA-256 `e8d0577e10ed5ac05add267c5379a792eacdcf04a8dcc8e00ff9092e499a7732`.

## 1.0.0 revision 2

The MUSHclient package tested under QEMU had SHA-256 `ed8e7ad99602ce390600c95fe824405a08cafe52c1204104b270dc578af2fe5b`. With its runtime files staged on Solaris 7, the executable passed the dynamic loader check and displayed its main window and Tip of the Day dialog under Xsun.

On a disposable Solaris 7 SPARC system, all 14 transferred files passed checksum verification. Native `pkgadd` installed the 13 dependencies and MUSHclient. The SPARC hardware package ran its driver installation scripts with root privileges. `pkgchk SSTmush` passed, and `ldd -r /opt/sst/bin/mushclient` resolved the installed libraries and symbols. Under Xsun, the installed client opened a world file and connected to a loopback TCP server. The server sent a greeting and Telnet DO TERMINAL-TYPE. It received WILL TERMINAL-TYPE from the client (hexadecimal FF FB 18).
