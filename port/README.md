# Solaris 7 SPARC port

This branch ports MUSHclient's existing implementation. Native code belongs at
its Solaris/wx boundary; do not replace the document format or write parallel
Telnet, trigger, alias, or script engines.

## Source ownership

* `port/wx/main.cpp`: native windows, drawing, input and wx socket transport.
* `port/resources/`: pinned original world-menu resource and its build-time wx
  translator. Menu captions, ordering, submenus and command names come from
  the upstream resource repository; unavailable actions remain disabled.
* `telnet_phases.cpp`: original Telnet negotiation, staged unchanged by the build.
* `port/xml/stage.py`: selects the original XML parser, world option tables,
  field declarations, option defaults, load/save methods, alias/trigger types,
  validation, comparison and ordering code, variables, and the original
  wildcard/variable expansion, trigger evaluation, sender, command queue timer,
  speedwalk expansion/reversal and direction table routines. Selected function bodies are not
  rewritten. The parser's three Windows includes are replaced with the native
  file/container boundary in `port/xml/platform.h`.
* `port/core/stage-regexp.py`: original regexp/wildcard code, excluding its
  Windows error dialog. `port/core/build-pcre.sh` builds the exact bundled PCRE
  sources. No substitute pattern engine is used.
* `port/xml/world.h`: native document and notification boundary. The general
  world loader still performs the original validation, defaults handling,
  password encoding, comments and duplicate-world-ID handling.
* `port/solaris/`: constructor/ELF and validation-runtime compatibility.

The two Windows option-notification tails in `scriptingoptions.cpp` use a native
notification hook under `SPARC_SOLARIS7_PORT`. Their value validation and storage
remain original. Explicit string casts in imported diagnostics accommodate the
SPARC variadic ABI. Original Windows paths remain available when that define is
absent.

The staged world field header is generated from the original option tables and
`doc.h`, rather than maintaining a second list of settings. Staging stops on
missing/ambiguous source anchors or field declarations. Generated files belong
in the build output, not in Git.

## Build and checks

Inside the existing Sunstorm userland build container with its prepared Solaris
sysroot and wxWidgets dependencies:

```
/opt/mushclient/port/wx/build-shell.sh
/opt/mushclient/port/tests/build-solaris.sh
```

The source mount must identify this focused checkout and should be read-only.
Use an isolated `/opt/output`. The outputs are `mushclient` and
`test-binaries/{telnet,xml,world,regexp,send}-test`. Cross-compilation does not execute
those binaries. Run them in an isolated Solaris 7 SPARC QEMU guest:

```
./test-binaries/telnet-test
./test-binaries/xml-test /tmp/mush-xml-test.mcl
./test-binaries/world-test /tmp/mush-world-test.mcl
./test-binaries/regexp-test
./test-binaries/send-test
```

The two `.mcl` arguments are disposable scratch filenames, not existing worlds.
They are overwritten by the regressions.

Host checks:

```
port/tests/run-telnet.sh
port/tests/run-xml.sh
port/tests/run-regexp.sh
bash -n port/wx/build-shell.sh
```

World option storage has the original Solaris/Win32 ILP32 contract and is tested
on the SPARC target. The native boundary deliberately rejects building that
storage with an LP64 host ABI rather than silently misreading four-byte fields.

## Old QEMU runtime

The tested guest has older compatibility/C++ runtime files. Its atomic helper
can recurse; its ELF iterator reports an ET_EXEC mapping address instead of a
relocation bias; its installed `libgcc` is not the matching unwind runtime for
the current cross compiler. These issues were isolated with native throw/catch,
startup and XML tests.

For private validation only, with the existing libsolcompat source mounted:

```
/opt/mushclient/port/solaris/build-test-runtime.sh /opt/output/test-runtime
```

Transfer `test-runtime` with the artifacts, then in the guest:

```
LD_LIBRARY_PATH=/absolute/path/test-runtime
LD_PRELOAD=/absolute/path/test-runtime/libmush-platform.so
export LD_LIBRARY_PATH LD_PRELOAD
```

This builds the existing atomic implementation, an ELF-iterator adapter, and
copies the compiler's matching C++ runtime libraries. It does not install over
any shared guest package. The companion runtime records source/artifact hashes.
Distribution package qualification remains a separate operation.

For visual acceptance, start a CDE session in the isolated guest and launch
the client with `DISPLAY=:0` under that session. Bare Xsun is useful for
low-level checks but omits the `dtwm` title bar, controls and resize border;
it is not the intended desktop presentation.

The native menu acceptance check in Solaris 7 SPARC QEMU/CDE verified the
`dtwm` title/controls, original menu hierarchy, connect/disconnect states,
input selection/cut/paste (`abc` removed and restored), and menu-driven
connection followed by a real socket send (`61 62 63 0d 0a`). The empty-clipboard
`BadAtom` failure was reproduced before the Motif-specific readiness fix.
Motif cascade callbacks refresh menu state when a dropdown opens; no recurring
menu polling is required.
These are emulated desktop checks; physical hardware remains untested.

The startup bridge detects an already-run constructor marker before using its
fallback walker. Running constructors twice registers duplicate destructors and
corrupts native container teardown. It also excludes ET_EXEC from DSO relocation
arithmetic. Both failures were reproduced on the target before their fixes.

## Current application behavior and remaining work

The native client exposes the original File, Edit, View, Connection, Input,
Display, Game, Window and Help menu hierarchy. Implemented native actions
include input editing/clipboard, connection controls, queue discard, output
scrolling/clear, echo control, status bar, fullscreen and window controls.
Full world saving and other unported commands remain disabled. Motif menu
state is refreshed explicitly because its automatic update behavior differs
from the Windows shell. Clipboard readiness checks avoid the unsupported
Motif Unicode data format (which otherwise raises X11 `BadAtom`), and Select
All passes an explicit character range to the native text widget. Popup focus
does not change the editing target away from the command input.

The native client can open `.mcl` worlds through File/Open or a positional world
filename, import original world settings plus alias/trigger definitions, and
connect through the existing wx transport. Loaded NAWS/window-width settings
feed the original Telnet handler. Canceling the connection dialog cancels the
action. Unavailable TLS/proxy transports are rejected explicitly.

Typed commands use the original `SendMsg`/`DoSendMsg` routines, including CRLF
splitting, IAC escaping, negotiated echo suppression and spam prevention. The
native socket boundary retains unsent bytes after partial writes. The original
queue timer uses a native wx timer. Speedwalk expansion/reversal is compiled
and checked as a dispatcher dependency; command interpretation is still pending.
The Telnet document owns and releases its zlib state and compression buffers
when a connection document is replaced. A counted-allocation regression
reproduced the previous leak before the fix.

The regression exercises original alias/trigger/variable load-save roundtrips,
wildcard captures, variable/name/clipboard expansion, and trigger evaluation. Importing definitions does **not** mean their command/line
execution paths are connected yet. The UI reports that limitation. World Save
is not exposed until all original document sections are loaded and serialized;
opening a world never overwrites it or discards unported sections on disk.

Next original components to connect:

* `evaluate.cpp`: connect the ported evaluator/expansion routines to the full
  command and line-action dispatch paths, including scripting.
* Original line/style/ANSI model, replacing the bring-up renderer's limited
  parser rather than adding another interpretation layer.
* Timers, macros, includes and complete document serialization.
* Existing Lua/plugin engine and native adapters for its platform services.
* Original compressed receive path, logging, complete input/history behavior,
  and remaining native dialogs.

This is a development port, not feature parity. No distribution recipe is
enabled or repinned by these builds. Physical hardware is reserved for explicit
final-validation authorization.
