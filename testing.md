# Solaris 7 SPARC testing

The MUSHclient package tested under QEMU had SHA-256 `ed8e7ad99602ce390600c95fe824405a08cafe52c1204104b270dc578af2fe5b`. With its runtime files staged on Solaris 7, the executable passed the dynamic loader check and displayed its main window and Tip of the Day dialog under Xsun.

The guest verified the transfer checksums for MUSHclient and all 13 dependency packages. Nine dependencies installed with `pkgadd`. The noninteractive installation stopped at `SSTsphw` when Solaris requested confirmation to run its installation scripts as root. The loader resolved the SPARC framebuffer and input libraries from the staged runtime. Installation of MUSHclient through `pkgadd` and a connection to a MUD remain unverified for this build.
