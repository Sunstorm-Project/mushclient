MUSHclient source
=================

Published to GitHub on 21st. January 2010

Author: Nick Gammon

This software is released under the conditions in the file docs/agreement.txt


## MUSHclient for Solaris 7 SPARC

The Sunstorm port runs Nick Gammon’s MUSHclient on 32-bit Solaris 7 SPARC
with a native Xt/Motif interface for CDE. It reuses the original world and
plugin formats, Telnet engine, triggers, aliases, and Lua scripting.

See the [Solaris build and test instructions](port/README.md#build-and-checks)
and [functionality audit](port/FEATURES.md) for verified configurations and
remaining differences from the Windows client.

**Physical SPARCstation 4.** MUSHclient running in CDE on the real 8-bit TCX
framebuffer, with a miniwindow testing color fills, text, and line drawing.

![MUSHclient color and drawing test on a physical SPARCstation 4 with TCX](port/screenshots/sparcstation-4-tcx.png)

**Emulated 8-bit TCX.** The PennMUSH Signal Gallery's 640 × 350 indexed BMP
stays visible over scrollback in Solaris 7 CDE under QEMU.

![MUSHclient showing the Signal Gallery indexed BMP during scrollback in 8-bit QEMU CDE](port/screenshots/qemu-8bit-indexed-bmp.png)

**MIDI settings.** Select General MIDI or Roland MT-32 compatible playback.
For automatic MT-32 setup, place Roland's `MTGM.MID` in
`$HOME/.mushclient/`.

![MIDI device settings in CDE showing the Roland MT-32 option and the per-user MTGM.MID path](port/screenshots/midi-settings.png)

## Original Windows source

To compile
----------

Certain directories only have skeleton files. These are because the "real" files are in separate libraries which you can download for yourself.

These libraries are (along with their home pages):

* pcre	  - <http://www.pcre.org/>
* png	  - <http://www.libpng.org/pub/png/libpng.html>
* sqlite  - <http://www.sqlite.org/>
* zlib	  - <http://www.zlib.net/>

In each of those folders is a **readme.txt** file which explains where to get the relevant libraries, and any minor adjustments needed to make them work with MUSHclient.

To run
------

You need to copy various files from the standard MUSHclient distribution release in order to test the compiled code.

They are not part of the source distribution because they are not, strictly speaking, the "source" required to compile it.

These files should be copied into the place where MUSHclient.exe was put by the compiler. In my case this would be the WinRel or WinDebug directories.

* Files

	* lua5.1.dll  - for Lua scripting
	* mushclient.hlp - help file
	* mushclient.cnt - help table of contents
	* tips.txt - tips shown at startup
	* spellchecker.lua - Lua file that does the spell checking (loaded at startup)

* Directories

	* **locale** directory (this has the resources file en.dll which contains menus, dialogs etc.)
	* **spell** directory (so the spell checker can find its dictionaries)
	* **lua** directory (if you are planning to use any Lua modules like "tprint")

Resources
---------

The resources used by MUSHclient are in the file en.dll (which resides in the directory "locale" mentioned above). To rebuild file you need to download the project	mushclient_resources which is on GitHub:

<https://github.com/nickgammon/mushclient_resources>