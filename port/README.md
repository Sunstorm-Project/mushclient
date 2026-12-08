# Solaris 7 SPARC port

This branch ports MUSHclient's existing implementation. Native code belongs at
its Solaris/Xt boundary; do not replace the document format or write parallel
Telnet, trigger, alias, or script engines.

## Source ownership

* `port/motif/main.cpp`: direct Xt/Motif windows, drawing and input, plus
  nonblocking POSIX sockets registered with Xt input callbacks.
* `port/telnet/`: toolkit-independent boundary for the original Telnet handler.
* `port/display/stage.py`: stages the original ANSI interpreter, `CLine`/`CStyle`
  types, style ownership/colour resolution, original `AddToLine` wrapping,
  colour conversion and palettes, Note/Tell and `SetNewLineColour` methods.
  Native note/echo delivery reuses the original display prefix and tab handling.
  Notes and echoes use the same output model as incoming text; the temporary
  fixed-colour line renderer has been removed. Note styles do not overwrite
  the saved MUD ANSI state, and notes do not consume pending Telnet/ANSI phases.
  `display_boundary.h` supplies native timing/container services. The temporary
  standalone ANSI parser has been removed.
* `port/resources/`: pinned original world-menu resource and its build-time native menu
  translator. Menu captions, ordering, submenus and command names come from
  the upstream resource repository; unavailable actions remain disabled.
* `telnet_phases.cpp`: original Telnet negotiation, staged unchanged by the build.
* `port/xml/stage.py`: selects the original XML parser, world option tables,
  field declarations, option defaults, load/save methods, alias/trigger types,
  validation, comparison and ordering code, variables, and the original
  wildcard/variable expansion, trigger evaluation, sender, command queue timer,
  speedwalk expansion/reversal and direction table routines, command stacking,
  alias dispatch, one-shot cleanup, action dispatch, and variable assignment. Selected function bodies are not
  rewritten. The parser's three Windows includes are replaced with the native
  file/container boundary in `port/xml/platform.h`.
* `port/core/stage-regexp.py`: original regexp/wildcard code, excluding its
  Windows error dialog. `port/core/build-pcre.sh` builds the exact bundled PCRE
  sources. No substitute pattern engine is used.
* `port/lua/`: builds the official Lua 5.1.4 VM matching the original public
  headers, using MUSHclient's original `luaconf.h` settings. The Solaris branch
  changes only the Windows 64-bit integer formatting spelling to `long long`
  and `%ll`; the SPARC target remains ILP32. The original bundled `rex`, `bit`
  and LPeg 1.0.0 libraries are built from the repository sources and registered
  before sandbox and world scripts run. `stage-modules.py` adapts include paths
  and Microsoft's 64-bit integer/conversion spellings; bit operations retain
  their original 64-bit operands within the 32-bit process. The original
  `lua_compress.c` utility module supplies compression, base64, hex, splitting
  and SHA-0/MD5/SHA-256. Its bundled hash sources use fixed 32-bit words and
  target byte order. `utils.readdir` uses native directory enumeration and
  large-file metadata on Solaris, retaining the filename-keyed table and
  nil/error contract. Creation time, archive and system attributes have no
  portable Solaris equivalent and are omitted. Native filenames are case
  sensitive; the original all-files `*.*` spelling also matches extensionless
  names. `stage.py` imports the original
  protected-call/traceback helpers and original `ParseLua`, dotted function
  lookup, both `ExecuteLua` overloads, and close routines. Native code supplies
  state lifetime and error notification. Callback marshaling is tested with
  real PCRE captures and original output style runs. Original Lua wrappers now
  connect Execute, Send/SendImmediate/SendNoEcho, SetVariable/GetVariable/
  DeleteVariable/GetVariableList, GetOption/SetOption, GetAlphaOption/
  SetAlphaOption, and GetWorld/GetWorldById. The original
  global fallback, world userdatum dispatch, stale-world checks, error codes
  and trigger/alias/timer/send-to constants are reused. Remaining world APIs
  remain pending. World Lua scripts now load through the original file-loader
  flow, with original global/item entry-point lookup, named alias/trigger/timer
  invocation and open/connect/disconnect/close events. The native file watcher
  invokes the original reload policy, and the original Reprocess Script File
  menu command is connected. World save callbacks run before serialization. World and plugin focus handlers follow native shell activation. Switching between the command and output panes preserves world focus. MXP start and stop callbacks run on the connected world.
  `port/xml/script_value.h` owns native text results for the original
  EMPTY/NULL/BSTR-returning methods. Their original Lua conversion arms are
  reused; this is internal text storage, not an external COM ABI.
  Note/Tell, ColourNote/ColourTell, note colour/style controls and Lua print
  wrappers also use the original implementations, with native output callbacks.
  Original `check`, sandbox initialization, package-library preference and the
  `os.exit`/`io.popen` overrides are restored. The native debugger dialog and
  bundled extension modules remain pending. Native engine ownership closes Lua
  while document data and output widgets are still alive.
* `port/xml/world.h`: native document and notification boundary. The general
  world loader still performs the original validation, defaults handling,
  password encoding, comments and duplicate-world-ID handling. Original colour
  table load/save routines preserve ANSI, bold and custom palettes.
* `port/solaris/`: constructor/ELF and validation-runtime compatibility.

The two Windows option-notification tails in `scriptingoptions.cpp` use a native
notification hook under `SPARC_SOLARIS7_PORT`. Their value validation and storage
remain original. `doc.cpp` routes Windows view/notepad services to native
callbacks, and `evaluate.cpp` routes alias script invocation to an explicit
script-engine boundary under the same define. Explicit string casts in imported diagnostics accommodate the
SPARC variadic ABI. Original Windows paths remain available when that define is
absent.

The staged world field header is generated from the original option tables and
`doc.h`, rather than maintaining a second list of settings. Staging stops on
missing/ambiguous source anchors or field declarations. Generated files belong
in the build output, not in Git.

## Additional world windows

Window > New Window opens another output and command view of the open world.
Views have independent scrolling and drafts. Commands run through the same
world, connection, scripting state, and command history. Moving between
views keeps that world focused for scripts and sound, and command APIs use
the focused editor. Secondary windows use the world's macros, keypad
commands, accelerator overrides, and command history. Page Up, Page Down,
and the original Ctrl navigation keys move only the view receiving the key.
The original world
window owns settings and closing the world.

## Window stacking

View > Always On Top applies to the last active MUSHclient world. On CDE
the application raises that world when another window obscures it. On
window managers that advertise EWMH's above state, the application requests
the window-manager layer. The preference is shared by the world windows.

## Toolbars

The native file, world, and activity toolbars dock above the world by default.
The world toolbar has two groups so it can reflow at narrow widths. The Info
Bar defaults to the bottom, above the status bar. `SetToolBarPosition` can
dock each bar on any side or float it in a native window. The View menu's
Reset Toolbar Locations command restores the default positions without changing
which bars are shown. The native preferences database saves scripted
positions and resets between sessions.

## Private fonts

`AddFont` loads a file into the application with FreeType. Other applications
use their normal X fonts. Lua can list registered families using
`utils.getfontfamilies` and select them with `WindowFont`. Existing Motif
controls and the world text panes use X font sets. Miniwindows draw private
fonts in one-bit coverage at the requested colour, including on 8-bit TCX.

## Lua locale files

The native client reads the original `Locale` value in `mushclient_prefs.sqlite`
and defaults to `EN`. The Lua translator loads from `locale/<Locale>.lua`
beside the executable or in the installed data directory. Existing native
message lookups use the script's `messages` table with English fallback.
`TranslateDebug` calls the optional `Debug` function in that same Lua state.
`GetInfo(69)`, `GetInfo(70)`, and `GetInfo(115)` report the translator path,
locale, and whether the script loaded. Motif menu and dialog labels continue
to use the native resources.

## Build and checks

Inside the existing Sunstorm userland build container with its prepared Solaris
sysroot, native Solaris Motif/X11 headers and staged C++/iconv/zlib dependencies:

```
/opt/mushclient/port/motif/build-shell.sh
/opt/mushclient/port/tests/build-solaris.sh
```

The source mount must identify this focused checkout and should be read-only.
Use an isolated `/opt/output`. The outputs are `mushclient` and
`test-binaries/{telnet,xml,world,regexp,send,command,trigger,time,timer,lua,script}-test`. Cross-compilation does not execute
those binaries. Run them in an isolated Solaris 7 SPARC QEMU guest:

```
./test-binaries/telnet-test
./test-binaries/xml-test /tmp/mush-xml-test.mcl
./test-binaries/world-test /tmp/mush-world-test.mcl
./test-binaries/regexp-test
./test-binaries/send-test
./test-binaries/command-test /tmp/mush-command-test.mcl
./test-binaries/trigger-test /tmp/mush-trigger-test.mcl
./test-binaries/time-test
./test-binaries/timer-test /tmp/mush-timer-test.mcl
./test-binaries/lua-test
./test-binaries/utils-test
# SDL bitmap loading uses OpenWindows libraries on Solaris 7.
LD_LIBRARY_PATH=${LD_LIBRARY_PATH:+$LD_LIBRARY_PATH:}/usr/openwin/lib ./test-binaries/script-test
```

The XML, world, command, trigger and timer `.mcl` arguments are disposable scratch filenames, not existing worlds.
They are overwritten by the regressions.

World XML also imports and serializes original macro names/types, keypad
bindings and print-style masks. The native client loads these sections, and
the world regression compares every stored entry after roundtrip. This restores
their file representation. The native client executes macros and keypad bindings.
World Printing edits the saved ANSI print styles. File > Print sends a
PostScript job to Solaris lp or saves it to a file.
File > Save World Details and Save World Details As
run the world and plugin callbacks, then use the original document serializer.
The Solaris writer closes a temporary file in the destination directory before
renaming it over the destination. Native `CArchive` file I/O and the original
XML detector provide the archive boundary needed by plugin and state loading.
Tests cover disk writes, file exceptions and ASCII/UTF-8/UTF-16LE detection.
Null-terminated UTF-16 conversion failed against the previous adapter and
passes after restoring the original API's trailing-null contract.

Host checks:

```
port/tests/run-telnet.sh
port/tests/run-time.sh
port/tests/run-lua.sh
port/tests/run-xml.sh
port/tests/run-regexp.sh
bash -n port/motif/build-shell.sh
```

World option storage has the original Solaris/Win32 ILP32 contract and is tested
on the SPARC target. The native boundary deliberately rejects building that
storage with an LP64 host ABI rather than silently misreading four-byte fields.

The Lua builder verifies the official archive against SHA-256
`b038e225eaf2a5b57c9bcc35cd13aa8c6c8288ef493d52970c9545074098af3a`
from <https://www.lua.org/ftp/>. Set `LUA_SOURCE_ARCHIVE` to an existing verified
archive for offline builds; otherwise it downloads the release over HTTPS.
The Lua regression covers original compatibility settings, integer formatting,
varargs, binary strings, modules, runtime tracebacks and altered debug tables.
When qualifying a system Lua library, run this test against its actual VM.
Lua 5.1.5 with the Sunstorm package configuration enables Lua 5.0's implicit
local `arg` table in vararg functions and provides `math.mod`. MUSHclient's
configuration disables both. The parser creates the local variable, so removing
legacy functions from the global environment cannot reproduce this behavior.
The older C module entry point `luaL_openlib` remains enabled.
The script regression covers original dotted lookup, numbered/named wildcards,
style tables, string/boolean/numeric results, invocation counts, script timing
including plugin contexts, compile/runtime errors, disabled callbacks and close.
It also runs the original `SendTo` script path against independent real Lua
states for the world and a plugin context, followed by real plugin-file loading.
World-wrapper checks exercise real sender bytes, original option/variable
validation, cross-world calls, and rejection of userdata for a closed world.
They distinguish missing variables from empty strings, preserve UTF-8 text,
and exercise original plugin variable isolation and protected option access.
The Telnet/output regression checks partial Tell composition, note colours and
styles, newline handling, startup note deferral, and interrupted ANSI state.
Script lifecycle checks cover file startup, global entry lookup, real named
alias/trigger/timer callbacks, missing-script one-shot behavior, reload into a
fresh VM, document access during finalization, parse-error shutdown and the
original standard-library overrides.
Original plugin callback dispatch is staged from `plugins.cpp`, with its Lua
branches, dispatch IDs/counts, argument order, result conversion and world
iteration. Tests cover disabled plugins/handlers, veto aggregation and early
stops, number/binary-string arguments, chained binary returns, real sender veto
and sent events, and context restoration after errors. Owned plugin engines
close while their own variable maps and document context remain available to
Lua finalizers. Native Telnet hooks reach the same world dispatcher. Every
packet split is checked for binary subnegotiation and the original
`OnPlugin_IAC_GA` spelling; the previous native spelling failed this check.
Original outstanding-note output now flushes startup notes and restores notes
deferred during callbacks at the paragraph boundary. The original whole-world
XML loader now handles regular/plugin includes, metadata validation, script
setup, entry-point resolution and sequence insertion. Native world loading uses
that path. Original install/list-change/close callbacks and variable state
serialization/restoration are connected; connect/disconnect callbacks follow
their original position after the world handlers. Install-time notes wait for
the native output sink. Plugin owners close before document maps or widgets.
The original callback names and table share one translation unit: a live app
test caught a split-unit initialization dependency hidden by the unit link order.
File-based tests cover included script/variables, duplicate and invalid IDs,
version requirements, syntax/missing-handler failures, scriptless plugins,
sequence ordering, saved-state reload and native path case sensitivity.
Nested metadata rejection previously deleted the enclosing plugin; the focused
Solaris check failed before the small ownership fix in `xml/xml_load_world.cpp`.
The loader now destroys only a context it created and restores its caller's
context on failure.
Original load/reload/unload, enable/disable, identity, support/installed checks,
variable access, SaveState, broadcast and Lua CallPlugin methods are connected.
Solaris regressions cover binary/multiple primitive arguments and results,
dotted function names, self-calls, unsupported cross-state types, runtime errors,
disabled plugins, callbacks, caller-context restoration and owned reload/unload.
The original plugin list and all 25 plugin-info fields are also connected.
Native owned values preserve text, numeric and boolean types, nil for absent
values, epoch-second Lua dates and one-based lists in plugin sequence order.
Target tests cover every field, empty lists, scriptless plugins and nested-call
caller identity. Other management APIs, a state-folder chooser/preferences
and plugin source editing remain pending. File > Plugins uses native Motif controls for installing, inspecting, enabling, disabling, reloading and removing plugins. Missing/unwritable state directories
report failure.
The complete original alias management API and Lua wrappers are connected:
add/replace/delete, enable, list/get/info, options, wildcard access, groups and
temporary cleanup. Original flag values and script-routine lookup are shared
with the existing evaluator. Target tests create and execute aliases through
Lua, checking named/wildcard captures, failed regexp replacement, generated
names, one-shot cleanup, callback deletion guards and plugin-map isolation.
Complete original trigger/timer management methods and Lua wrappers are also
connected, including typed inspection, options/groups, reset, cleanup,
StopEvaluatingTriggers and the DoAfter family. Original cross-plugin alias,
trigger and timer list/info/option wrappers select the proper document context.
Tests drive Lua-created triggers through paragraph processing and timers through
the original scheduler, including protected callbacks, one-shots, delayed
command/note/speedwalk actions and native conversion of OLE timer dates.
A focused Solaris regression reproduced an upstream SetTimerOption typo:
switching interval/at-time copied the hour into the minute field. The original
method now copies each corresponding minute field; both switch directions are
checked. Configuration editors remain separate work.
Original associative-array methods and all 19 Lua array wrappers are connected,
including Lua table import and keyed-table listing. The original comparator
preserves numeric key/name ordering. Native storage retains world/plugin arrays
through script finalizers and releases remaining maps with their owner. Target
regressions cover empty/missing results, duplicate status codes, case-sensitive
keys, numeric ordering, escaped delimiter/backslash roundtrips, table imports,
cleanup, plugin isolation and both world/plugin finalizer access. Shared
GetWord/StringToVector helpers remain the original implementations and now live
in the document unit so array import and Lua function lookup use the same code.
All 21 original document database APIs and Lua wrappers are connected to the
bundled SQLite 3.50.1 engine. Canonical test/app recipes compile the original
sqlite3_wrapper.c options (soundex, FTS3/parentheses, R-tree and URI support).
Database IDs remain shared by a world and its plugins, as in the original.
Native ownership retains handles through script/plugin finalization and closes
outstanding statements/databases when the world is destroyed. Tests cover SQL
row types, prepared/reset/finalize state, error codes, transactions, 64-bit row
ID strings, disk reopen, plugin sharing, URI databases and bundled extensions.
A focused host check reproduced an upstream failed-open handle leak (4,464 bytes
after three attempts); closing that SQLite handle in the original error path
returns usage to baseline. The same cleanup assertion passes on Solaris SPARC.
A pending read cursor at world close also releases its lock for a new writer.
The original lsqlite3 module is also registered in every Lua world/plugin VM
and available through require('sqlite3'). It shares the bundled SQLite engine
and retains the original prepared binding, BLOB, iterator and callback methods.
Host and SPARC checks exercise binary BLOB values, named/positional parameters,
statement reset/finalize, transactions and scalar/aggregate Lua callbacks.
A focused check failed on the original module's large-row-ID handling: comparing
an integer after implicit conversion to double could not detect rounding. The
original module now checks conversion bounds and casts back before choosing a
number or exact decimal string; row-ID fallback uses SQLite's portable formatter.
Queries, callback arguments, INT64_MAX row IDs and exactly representable large
numbers are covered by the module regression. Canonical target coverage now has
14 core suites; the host Lua runner includes this module regression as well.
The original bc Lua module and GNU bc arithmetic core are connected. Native
module setup initializes the shared zero/one/two constants once and registers
the original cleanup at process exit. The original process-wide digits setting
is preserved across world/plugin VMs. Host and SPARC tests cover exact 128-bit
powers and larger decimal operations, comparisons/metamethods, quotient and
remainder, modular powers, square roots, decimal precision and error contracts.
Concurrent and reopened Lua VMs retain their arithmetic values after another VM
closes. The native world-VM test also checks module loading and exact arithmetic.
Bundled-module checks exercise PCRE captures and failed matches, LPeg captures
and complete-input grammar rejection, bit operations above bit 31, signed
shifts, radix roundtrips, validation errors and `require` table identity.
The utility regression covers hash vectors, binary compression at four levels,
base64 wrapping/roundtrips, hex validation, split limits and directory metadata,
wildcards and errors. On Solaris SPARC the same hash check fails with the
original forced little-endian setting and passes with native byte order.

For a native app/socket smoke test, `port/tests/lua-fixture.mcl` and
`lua-fixture.lua` use only a credential-free guest-loopback peer. The canonical
test build also produces `test-binaries/lua-fixture-server`. Copy these three
files beside the app, create a fresh marker directory, and start the peer.
Run the app from that directory with `MUSHCLIENT_AUTOCONNECT=127.0.0.1:4057` and
`MUSHCLIENT_TEST_MARKER_DIR` set to the marker directory. The peer must receive
LUA_CONNECTED_MARKER, LUA_ALIAS_MARKER, LUA_TRIGGER_MARKER and LUA_TIMER_MARKER.
The marker directory records open/connect/alias/trigger/timer and any callback
errors; peer exit and normal window close add disconnect and close markers.
Do not connect worlds containing credentials to this diagnostic peer.

`plugin-fixture.mcl` includes that world and `plugin-fixture.xml` to test real
plugin execution. Copy all four fixture files beside the app and create a
`state/` directory in the working directory. The plugin writes `plugin_*`
markers and sends PLUGIN_CONNECTED_MARKER, PLUGIN_ALIAS_MARKER,
PLUGIN_TRIGGER_MARKER and PLUGIN_TIMER_MARKER. PLUGIN_VETO_MARKER must never
reach the peer. Normal close records close/save/finalizer markers. Restart from
the same working directory with a fresh marker directory: `plugin_install`
must advance from 1 to 2 and the saved variable must be restored.

## Local PennMUSH integration backend

`port/tests/pennmush/` builds a pinned Linux test server under OrbStack with a
persistent world volume and loopback-only port 4201. Its small sample world
has two connected rooms, a described brass lantern and a normal test account.
The backend verification checks login, movement, object inspection, speech,
ANSI output and logout, including a repeat after a clean server restart.
An SSH remote forward lets the restricted Solaris guest connect to the same
loopback port. Credentials and generated login world files stay in private
scratch storage outside this repository.

## Sunstorm package payload

Run `port/motif/stage-install.sh /opt/output/mushclient <staging-root>` from
a full source checkout or archive after the native build. It stages the
executable under `/opt/sst/bin` and the upstream Lua, plugins, name lists and
documentation under `/opt/sst/share/mushclient`. The Solaris Lua default
search path includes the installed modules and still searches the working
directory first. Shared libraries are supplied by the Solaris and Sunstorm
runtime packages. The plugin chooser uses the bundled directory when the
working directory has no plugins directory. Name generation also finds the
bundled list after checking local files and the directory beside the client.
Saved name-file choices continue to apply. The Solaris client creates the
working directory's private `state/` folder on the first plugin state save.
File > Global Preferences saves the plugin and state folders using MUSHclient's
original `PluginsDirectory` and `StateFilesDirectory` keys. Relative paths
can use Windows or Solaris separators. A blank state folder disables saves.
Global Preferences also selects the original default colour set (`.mcc`).
New worlds use it when configured. Existing worlds follow their saved
`use_default_colours` option, and File > Reload Defaults reapplies it.

The private SVR4 preview passed `pkgadd`, `pkgchk` and `ldd -r` on
Solaris 7 SPARC. The installed client opened an existing-format world in
8-bit CDE and exercised its loopback Telnet connection, ANSI-styled trigger,
alias and timer callbacks, installed Lua modules and Calculator plugin, and
miniwindow drawing and pixel readback. This run used the GCC 15 runtime
matching the build and libsolcompat's corrected ET_EXEC relocation bias,
with no loader or Lua path overrides.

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
LD_LIBRARY_PATH=/absolute/path/test-runtime:/opt/sst/lib:/usr/openwin/lib:/usr/dt/lib
LD_PRELOAD=/absolute/path/test-runtime/libmush-platform.so
export LD_LIBRARY_PATH LD_PRELOAD
```

This builds the existing atomic implementation, an ELF-iterator adapter, and
copies the compiler's matching C++ runtime libraries and the SDK's SDL2_mixer
library. The OpenWindows search path resolves the installed SDL2 backend's
transitive libdga dependency. It does not install over
any shared guest package. The companion runtime records source/artifact hashes.
Distribution package qualification remains a separate operation.

For visual acceptance, start a CDE session in the isolated guest and launch
the client with `DISPLAY=:0` under that session. Bare Xsun is useful for
low-level checks but omits the `dtwm` title bar, controls and resize border;
it is not the intended desktop presentation.

For manually started Xsun sessions, keep Solaris's default font path. It
includes `/usr/openwin/lib/X11/fonts/F3bitmaps`, which provides the CDE
`dt-interface` aliases. The Latin system alias resolves to Lucida Sans.
An explicit bitmap-only `-fp` override can remove those aliases and change
the appearance of menus and status text.

The direct Xt/Motif shell was checked in Solaris 7 SPARC QEMU/CDE with
`dtwm` decorations, all nine top-level menus, the original File dropdown,
world-open dialog, and a real PennMUSH session. Keyboard input exercised the
private login alias, `look`, wildcard movement aliases in both directions,
and red ANSI output. Six target regressions passed after the boundary move.
Native Select All/Cut/Paste removed and restored `copper` through the menus.
Edit > Select All selects the transcript when the primary output pane has focus
and selects the command text when the command editor has focus. World Output settings
can freeze the transcript during a text drag and copy the selection as text or HTML.
With automatic pause enabled, scrolling back holds the transcript. Returning
to the bottom resumes following unless Keep output paused at bottom is enabled.
Scrollback position retention and window-state changes still need separate
acceptance on the direct shell.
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
File commands include world save, save as and session logging. Motif menu
state is refreshed explicitly because its automatic update behavior differs
from the Windows shell. Clipboard readiness checks avoid the unsupported
Motif Unicode data format (which otherwise raises X11 `BadAtom`), and Select
All passes an explicit character range to the native text widget. Popup focus
does not change the editing target away from the command input.

`port/motif/main.cpp` resolves menu fonts through native `fontList` and
`systemFontList` resources, falling back to CDE's interface-system alias when
neither is configured. It applies that font list to menu buttons/items while
preserving the original generated hierarchy and event bindings. The menu-font
change was checked under Solaris 7/CDE with the normal interface alias and a
temporary smaller `systemFontList` override; session resources were restored.
Native stock dialogs also inherit system/user font resources. The world-output
renderer still needs its complete original font/colour settings. The native output view now decides
whether to follow new output from the previous line count, so crossing the
first page boundary no longer freezes a view that was at the bottom. In the
real PennMUSH session, following output exposed the newest ANSI marker while
explicitly scrolling to the start kept that position across a new response.
The shell uses Xt/Motif directly; wxWidgets is no longer a build or runtime
dependency. Socket readiness uses Xt input callbacks, without periodic polling.
A ten-second connection deadline preserves the previous shell behavior.

File > Import imports selected world sections from a file or the X clipboard
using the original XML loader. Import leaves plugin installation to File >
Plugins.
The File menu keeps the ten most recently opened or saved world files in
the preferences database. Choosing one reopens it through the same lookup
used by File > Open.

Edit > Notepad opens the current world's notepad and can seed it with the
command selection or selected output. Flip to Notepad reuses it. The
notepad can save UTF-8 text and copy a selection back to the command line.
The Lua notepad APIs create, append, replace, read, list, activate, save,
close, and apply read-only state. Title lookup is case-insensitive and
limited to the current world. `GetNotepadList(true)` lists all open pads.
`SaveNotepad` uses the original default-filename behavior.

The native client can open `.mcl` worlds through File/Open or a positional world
filename, import original world settings plus alias/trigger definitions, and
connect through the native POSIX socket transport. The original Telnet handler
reports the primary output pane's row count and wrap width when NAWS is negotiated
and the reported dimensions change. Auto Wrap Window Width fits the current
output font when the active primary view is resized. With an output font loaded,
CHARSET accepts the configured UTF-8 or US-ASCII mode when the server offers it.
Canceling the connection dialog cancels the action. The native transport supports SOCKS 4, SOCKS 5 and TLS. TLS uses
the Sunstorm OpenSSL package and verifies the certificate chain and destination
name or IP address. OpenSSL uses its default trust paths and also loads
`/opt/sst/etc/ssl/certs/ca-bundle.crt` when present.

Game > Configure > Connecting edits the character credentials, automatic
MUSH, Diku or MXP login mode, and extra connection commands. Passwords are masked
in the dialog. The original send path suppresses local echo and log entries
for password-bearing commands. Automatic login uses only the saved world
address. MXP credentials are sent only on secure MXP requests. Password
requests are ignored after the first eleven sent command lines.

Game > Configure > Notes edits the multiline notes stored in the world file.
The MXP / Pueblo page controls when MXP starts, Pueblo detection, and
hyperlink underline and colour handling. The Telnet adapter applies changes
to the current world without a reconnect.

Game > Configure > Scripting configures the world Lua file, command prefix,
reload policy, and world and MXP callback names. Applying a new script file
loads it through the existing Lua engine and updates file monitoring.

Game > Configure > Paste to World and Send File edit independent defaults
for transfer framing, echo, confirmation, commented softcode and pacing.
Multiline preambles and postambles are sent as separate world commands.

Game > Test Trigger sends simulated input through the ordinary display and
trigger path while disconnected. It accepts the original backslash byte
escapes and includes a picker for ANSI, MXP and Telnet byte sequences.
The Unicode control inserts the UTF-8 bytes as hexadecimal escapes.

Game > Configure > ANSI Colours and Custom Colours edit the original world
palettes. Swatches use the output colormap allocator. The world retains
exact RGB values even if the current display has a limited palette.

Game > Configure > Output edits the original scrollback, wrapping, spacing,
text style, pause, and Telnet settings. Choose Font lists installed Xsun
fixed-width fonts and stores the selected font name with the world. The CDE
font applies when requested or when a saved font is unavailable. Lua `GetInfo(240)` reports
the active output font width used for automatic wrapping. A positive saved
`line_spacing` sets the full row height in pixels. Zero uses the font height.

Game > Configure > Commands edits the world defaults for stacking,
speedwalk pacing, command history, and tab completion. Active worlds
apply speedwalk delay changes to the command queue immediately.

Game > Send to All Worlds lists connected worlds and remembers selections
and echo for the current application session. The command sends each line
through the selected world's normal send and logging path.

Lua `Simulate()` uses the same input path. `GetInfo(123)` reports when a
callback is handling simulated input, including nested calls. The port
also returns original `GetInfo` values for connected document properties,
script state and collection counts. Unported information IDs return nil.
Resource-path queries use Solaris separators. The executable and its
asset directories follow the actual launcher path when invoked through PATH.
The current-directory query tracks directory changes after launch.
Live `GetInfo` queries report Telnet echo, subnegotiation data, MXP and Pueblo
activation, MCCP byte totals and mode, and the native output view state.

Typed commands now enter the original `Execute`, `EvaluateCommand` and
`ProcessOneAliasSequence` routines. The original `SendTo` dispatcher routes
actions to the sender, output, variables, status, queue and native UI services.
World commands use the original `SendMsg`/`DoSendMsg` routines, including CRLF
splitting, IAC escaping, negotiated echo suppression and spam prevention. The
native socket boundary retains unsent bytes after partial writes. The original
queue timer uses a native Xt timeout. Speedwalk expansion/reversal is compiled
and connected through the original evaluator. Idle sockets do not schedule output repainting.
The native socket now enters the original `doc.cpp` receive/inflate loop,
with the original MCCP 1/2 transition blocks in the Telnet filter. The platform
boundary supplies bounded socket-input copies, native nanosecond counter units,
raw-log notification and the original ANSI/display path. World
`disable_compression` controls negotiation. The original initial decompression
buffer size is retained. A receive error stops further input and invokes the
native disconnect boundary. Raw-log notification is an integration hook;
complete logging lifecycle/options remain pending.

The focused regression reproduced an original MCCP 1 handler bug: after SE,
the parser remained in negotiation state, dropping the first decompressed
character (`red` became `ed`). The fix is in `telnet_phases.cpp`, clearing that
phase on successful initialization. The same host regression passed after the
fix. Host and Solaris 7 SPARC tests cover both MCCP versions across every
two-packet boundary, one-byte input, ANSI output, plain text after stream end,
high compression ratio, disabled compression and corrupt-stream disconnect.
All fourteen core suites passed on SPARC with this integration.

`python3 port/tests/mccp-fixture-server.py --version 1` (or `2`) runs a credential-free peer bound
to host loopback port 4058. In QEMU user networking, launch `mccp-fixture.mcl`
with `MUSHCLIENT_AUTOCONNECT=10.0.2.2:4058` and a fresh writable
`MUSHCLIENT_TEST_MARKER_DIR`. The guest needs access to the host loopback peer;
restricted QEMU networking prevents this. Live CDE checks passed for both
versions: bytewise compressed input retained the full line, ANSI styles reached
the original Lua trigger callback, trigger actions reached the peer, and a
plain suffix triggered after decompression ended. Peer disconnect and normal
app close were verified. These are functional checks, not new screenshot or
physical-hardware acceptance.

The Telnet document owns and releases its zlib state and compression buffers
when a connection document is replaced. A counted-allocation regression
reproduced the previous leak before the fix.

The regressions exercise original alias/trigger/variable load-save roundtrips,
wildcard captures, variable/name/clipboard expansion, and trigger evaluation.
Alias command execution and native incoming trigger actions are active. World timer scheduling and actions are active.
Lua engines and plugin loading from world includes are active through the
original loader and dispatcher described above. Scripting APIs and plugin
management UI remain incomplete; unavailable scripting languages report that
they cannot execute.

The command regression checks ordering, keep-evaluating, disabled aliases,
one-shot deletion, variable and output actions, command-stack escaping, empty
commands, recursion limits, and isolation of plugin-context one-shot cleanup.
On Solaris 7 SPARC under CDE, the same `.mcl` fixture sent raw `go north` on the
previous application and `walk north torch` after the original evaluator was
connected. Typed one-shot commands sent `single` then raw `once`; a local-output
alias emitted its note without a network packet. Native clipboard expansion
sent `clipboard copper` after cutting `copper` from the command widget. All wire
commands included the original CRLF terminator.

The native input now uses the original `CSendView::SendCommand`, history and
recall bodies through `NativeCommandView`. This preserves auto-say, original
history text, duplicate/pruning rules, negotiated no-echo suppression,
auto-repeat and typing-replacement confirmation. Up/Down and Alt+Up/Down call
the original sequential/partial recall routines. The original command/history
Lua wrappers and plugin command-changed notifications share the actual Motif
text widget. The edit boundary converts Motif locale-character positions to
original string byte offsets and preserves the active caret for reverse
selections. Shift+Tab completes original function names, Lua table entries, and words added through ShiftTabCompleteItem. Lua Accelerator, AcceleratorTo and AcceleratorList use the original key names and dispatch through Xt. Original macro send/replace/insert and keypad execution are connected as described below.

Macro and keypad execution reuse the original `SendMacro`, `OnMacroCommand`
and `OnKeypadCommand` bodies. This retains macro send/replace/insert modes,
typing confirmation, history preferences and temporary auto-say suppression.
Enabled keypad commands execute without command history; disabled keypad keys
insert their literal digits/operators. The native shell translates the 82
macro/keypad bindings from the pinned original accelerator resource, including
Control/Shift function keys and Control keypad variants. NumLock navigation
aliases map to the physical keypad. Other accelerators and menu actions remain
separate pending work. `macro-fixture.mcl` exercises native editing macros and
literal keypad input using the input fixture's plugin markers. The edit adapter
emits the original change notification after programmatic selection replacement,
so insertion macros update plugin callbacks and the changed-typing state.
All fourteen core regressions passed on Solaris 7 SPARC QEMU after this
change. The live CDE fixture passed plain/Control/Shift function-key macros,
normal/Control literal keypad input and a NumLock modifier state, with plugin
change notifications checked after each action. Both diagnostic windows were
closed normally and confirmed absent from the X window tree.

Tab uses the original `str_prefix`, `TabCompleteOneLine` and `OnKeysTab`
bodies. Default completion words retain priority over recent output, with the
original delimiter, case, spacing, selection and line-limit behavior. The native
output adapter supplies a bounded list of references to completed lines plus
the current unfinished line; it does not copy text or mutate trigger paragraph
storage. The original `OnPluginTabComplete` callback can transform a match.
Ctrl+Backspace and the Recall Last Word menu action use original
`OnRepeatLastWord`, preserving the preference between last-word recall and
word deletion. `completion-fixture.mcl` and its Lua plugin exercise defaults,
output-buffer matching, plugin transformation and native deletion. Dynamic
accelerators and the remaining editing UI are pending.
All fourteen core suites passed on Solaris 7 SPARC QEMU. The CDE runtime
fixture verified default and actual-output matches, plugin transformation,
repeated Ctrl+Backspace deletion and change notifications on the real Motif
widget. The diagnostic window closed normally and was confirmed absent.

`port/tests/input-api.h` runs with the script regression. The native runtime
fixture `port/tests/input-fixture.mcl` includes `input-fixture.xml`; set
`MUSHCLIENT_TEST_MARKER_DIR` to a fresh writable diagnostic directory. It checks
forward/reverse selection, caret, replacement and history APIs on the actual
widget, and records subsequent command changes for key-driven recall checks.
`port/tests/xkey.c` sends diagnostic keys only to an explicitly supplied window
ID. In Solaris 7 SPARC QEMU under CDE, widget API checks, sequential recall,
partial recall and normal close all passed. These functional checks do not
establish current screenshot/rendering acceptance. All fourteen core suites
passed with this integration. The native shell uses `NDEBUG`, matching the
release-mode core tests and avoiding original debug TRACE of typed prefixes.

Logging now stages the original five logging APIs, `WriteToLog`, `FormatTime`,
`LogCommand`, HTML colour renderer and processed-output/note logging blocks.
The native document closes its log after plugin and Lua cleanup. The original
timer-driven flush/reopen path remains in the connected timer code. The formatter
uses the startup directory captured by the native application, native default
log/world directories and `strftime`. Lua bindings are the original wrappers.

Output logging runs after the original trigger dispatcher decides whether to
omit the line from the log, before native output omission removes its storage.
Notes use their own read-only paragraph view so logging a note from a trigger
callback does not replace the active trigger paragraph. Command logging and raw
receive logging retain their original separate paths; raw mode bypasses the
formatted command/output/note paths. All fourteen core suites passed on Solaris 7 SPARC QEMU. The connection handler runs the original automatic log startup before world and
plugin connect callbacks. The MFC time adapter expands the unpadded 12-hour
field in the session header. File > Log Session opens native Motif controls for
the original line count, preamble, append, world-name, output, command and note
options. The file chooser passes the final settings and a view of completed lines
plus the current line to the original retrospective writer in doc.cpp.

`port/tests/logging-api.h` checks the API lifecycle, substitutions, append,
HTML escaping, output omission, notes and binary writes in the script regression.
For native qualification, run the existing loopback peer with
`python3 port/tests/mccp-fixture-server.py --logging` and open
`logging-fixture.mcl` with `MUSHCLIENT_AUTOCONNECT=10.0.2.2:4058` and a fresh
`MUSHCLIENT_TEST_MARKER_DIR`. Its Lua plugin checks actual colored HTML log
contents for command, output and note text, trigger omission and the close
postamble. Set `MUSHCLIENT_TEST_LOG_MODE=raw` for the raw-mode run: the plugin
checks Telnet/ANSI bytes, plain suffix and the raw copy of a line omitted from
formatted logging, while excluding notes and postamble. Both live runs passed
on Solaris CDE, disconnected normally and closed their diagnostic windows.
These checks are separate from screenshot and physical acceptance.

To check automatic logging with the same loopback peer, open
`auto-logging-fixture.mcl` with `MUSHCLIENT_TEST_LOG_MODE=auto` and set the
marker directory to the absolute path of `markers` under the launch directory.
The plugin checks the open log and its header during the connect callback.

Game > Configure > Logging edits the world's automatic log filename,
content and format flags, and the file and line templates used by the
original logger. These settings are saved with the world.

For the manual dialog, open `port/tests/session-dialog.mcl` in a fresh working
directory without connecting. Select File > Log Session and accept the line count
and suggested `session.txt`. Select Log Session again and confirm close. The
file should contain the preamble, world-load notes and the close postamble.
This sequence passed on Solaris 7 SPARC under QEMU using Shift+Ctrl+J and the
Motif dialogs. The core regression also checks wrap boundaries, omission and
selection of the last completed line before an unfinished tail.

The Xt event loop owns the process lifecycle. SDL starts audio with its
signal handlers disabled, so Unix SIGTERM still terminates the process
after playback has begun.

The native shell links the Solaris SDL2 and SDL2_mixer libraries for frame
sound. The original world.Sound and trigger playback paths dispatch
OnPluginPlaySound before reaching the frame. A plugin can call Sound again to
use the native device without dispatching itself recursively. Stop Sound
Playing sends the original empty-string plugin callback. The SDL audio
subsystem opens on demand. WAV playback uses a mixer channel and other
files use the installed music decoders.

Open **File > Global Preferences > MIDI Settings** to select General MIDI
(the default) or Roland MT-32 compatible. Choose the latter for Roland MT-32,
CM-32L, the LA part of the CM-64, LAPC-I, and compatible emulators. Roland
also lists the D-5, D-10, D-20, and D-110 for this setup file.

For automatic MT-32 setup, download Roland's
[MT-32 General MIDI setup and instructions](https://www.roland.com/global/support/by_product/all/general_apps_tools/508451ba-ab7a-44bb-979c-a4097dfe1142/).
Create `$HOME/.mushclient` if needed, then extract Roland's file and copy it
to `$HOME/.mushclient/MTGM.MID`. If you previously kept the file beside
`mushclient_prefs.sqlite`, move it to the home-directory location. MUSHclient
also accepts the lowercase filename `mtgm.mid`. The same setup file works
from any launch directory and is supplied by the user.

MUSHclient waits for Roland's setup to finish before starting the first
MIDI song in an MT-32 session. Select **Disable automatic MTGM.MID setup**
for native MT-32 scores or a module already configured the way you want.
General MIDI mode plays songs directly.

On Solaris 7 SPARC under CDE, a Lua world-open handler returned `eOK` for
the setup file. With the updated Sunstorm SDL2_mixer backend, a test capture
of writes to `/dev/midi0` matched all 27,211 expected SysEx bytes. This
check used QEMU and a capture file in place of the external MIDI device.

Open `port/tests/sound-fixture.mcl` with its Lua script in a disposable working
directory. It writes a short stereo WAV and checks the original API results.
For PCM verification, select SDL_AUDIODRIVER=audio and capture the QEMU
audio backend attached to the emulated CS4231. The 44.1 kHz QEMU capture
contained all 11,024 source stereo frames, alternating between (1024, 2048)
and (-1024, -2048), in order. Numbered sounds use an independent ten-slot bank per document. Original source
selects the automatic slot, validates file arguments and computes DirectSound
attenuation. The Solaris mixer converts WAV input to stereo signed PCM, mixes
active slots, and advances a muted foreground sound while the main shell lacks
focus. GetSoundStatus reports 2 for a looping slot as specified in the original
method's contract. The Windows implementation checks PLAYING before LOOPING
when both status flags are present.

To exercise numbered sounds, launch `sound-buffers.mcl` with its Lua script
beside the executable and a writable `sounds` subdirectory. The test checks
slot allocation, failure and replacement ordering, loop adjustment and stop.
The captured device samples reached (4000, 200) when the looping file played
at full volume on the left and the memory buffer at -20 dB on the right.
The bundled MSP plugin uses Lua on Solaris. It handles inline SOUND and MUSIC
directives with local files through the same Sound API. Use `set_msp_path`
to select the media directory. The plugin accepts Telnet WILL MSP when
enabled. It supports V (volume), L (play count), P (effect priority), and independent Off commands
for sound effects and music. T (class) looks in a lowercase class directory
for an unqualified filename before falling back to the media root. Filename
wildcards choose a matching local file for each play, including repeats.
C=1 keeps the same music playing while applying the new volume and repeat
count. C=0 restarts it. MSP repeats are scheduled after each play finishes.
U (download URL) can fetch missing media through the installed Sunstorm
`/opt/sst/bin/curl`. Use `msp:downloads on` to enable it and
`msp:downloads off` to disable it. Local files take precedence. `Off U=...`
sets the server default for the current connection. Transfers use HTTP or
HTTPS, run outside the GUI process, and enter the media directory only
after successful completion.
The Solaris 7 QEMU test downloaded the exact WAV bytes from HTTP and HTTPS
loopback servers. For HTTPS it used a fixture trust bundle and confirmed
that a hostname mismatch leaves no cached file.

World saves use the native Save World Details commands and the original
XML serializer. The save path runs world and plugin callbacks and preserves
the tested regular includes and plugin state.

## Preview acceptance

The native SVR4 preview installs on Solaris 7 SPARC with its declared Sunstorm
dependencies. The build pipeline has a preview recipe and distribution
publication remains gated.

The installed `021403e` preview passed the loopback Lua world checks for
ANSI triggers, aliases, timers, bundled plugins and miniwindows. Live peers
also confirmed MXP entity and element updates, MudMaster chat traffic, and
MSP negotiation with a split sound cue. The MSP plugin opened the expected
WAV, and the SDL dummy driver exercised numbered file and memory playback.
See [the functionality audit](FEATURES.md) for the checked behavior and
physical acceptance still required.

## Native shell validation checkpoint

The branch includes upstream master through `0f3064d2ca58e24b38399a8a1ecd3e3253e1a4d9`
(October 30, 2026), merged without replacing the port changes.
The direct Motif shell cross-builds as a Solaris 7 SPARC executable. The six
original-core regressions pass in the isolated Solaris guest. Native desktop
checks and remaining original-engine integration are separate acceptance gates.


## Original output checkpoint

The native output buffer owns original `CLine` objects and their `CStyle` lists.
The original `Phase_ESC`/`Phase_ANSI`, `ansi.cpp`, `GetStyleRGB`, `RememberStyle`
and `AddStyle` overload handle incoming style changes. Native drawing resolves
those styles and paints foreground/background, underline and strikeout. Italic
flags select an italic font when available; the current CDE fallback can remain
upright. Lua and world files retain the original RGB values. The renderer requests
read-only colours in the drawing area's colormap. On an exhausted 8-bit TCX it
selects the nearest colour for which it holds a read-only reference, so desktop
palette changes cannot recolour existing output.

On an 8-bit PseudoColor CDE display, run the cross-built `tcx-colours` with
`DISPLAY=:0`. It fills a private, uninstalled colormap, changes a writable
cell, reads back a drawn pixel, and checks that the renderer released its colour
references.

Host and Solaris Telnet regressions exercise every two-packet split of an ANSI
stream containing bold/reset, 256-colour, 24-bit RGB, background and inverse,
including style carryover to the next line. The Solaris world regression checks
original palette import and serialization roundtrip. All six target regressions
passed. A private loopback ANSI fixture was visually checked under Solaris 7/CDE
for these colours, backgrounds, underline, strikeout, carryover and pending prompt.

The original `AddToLine` and `StartNewLine_KeepPreviousStyle` now accumulate and
wrap incoming text, preserving word-wrap, paragraph-indent and style-run movement.
Native line allocation and notifications remain separate. Completed lines are
published after the current byte finishes, because the original wrap routine can
adjust the previous line after allocating its successor. They are delivered before
reading subsequent packet text, matching the original trigger timing. The UTF-8 length adapter
uses UTF-16 counts, including surrogate pairs, rather than byte counts; ASCII
length queries avoid opening an encoding converter.

Host and Solaris tests check every packet split of word-wrap, indentation,
fixed-width, colour-boundary and two-/three-/four-byte UTF-8 cases. All six Solaris
regressions passed. CDE checks covered the existing PennMUSH world's loaded wrap
settings and a separate 40-column word-wrap fixture with coloured backgrounds.
Complete display processing, reflow, MXP actions,
selection/search and full font handling are not claimed complete.

The trigger runtime imports the original `ProcessOneTriggerSequence` and the
paragraph-assembly, plugin-ordering, named-script lookup and one-shot cleanup
ranges from `ProcessPreviousLine.cpp`. `port/xml/trigger_boundary.cpp` supplies
native paragraph lifetime and output notification services around those ranges.
The native client removes omitted paragraphs before displaying replacement notes
and invoking deferred callbacks. Echo and note lines retain their classifications
and do not feed incoming triggers.

The Solaris trigger regression checks wildcard variable/clipboard actions,
keep-evaluating order, omission, one-shot deletion, colour filtering, style-run
splits, multiline matches, plugin/world ordering and plugin-context isolation.
A CDE fixture verified omission/replacement of a wrapped paragraph, restyling,
and pasting a trigger-captured wildcard from the Motif clipboard.

Named Lua trigger scripts and original plugin loading are connected as described
above. Audio, Lua deferred-style metadata and recursive simulated-input
processing still require the remaining audio/full-receive integration.


## Original timer checkpoint

`port/time/stage.py` imports the original `mcdatetime.h/.cpp`; native adapters
provide its Windows calendar/local-time/counter services. The OLE calendar
contract is documented by [Microsoft](https://learn.microsoft.com/en-us/cpp/atl-mfc-shared/reference/coledatetime-class).
The original `ResetOneTimer`, `ResetAllTimers`, `CheckTimerList`, `CheckTimers`,
`SortTimers`, reset-menu action and timer XML load/save routines are compiled.
Only Windows chat cleanup, status UI and script invocation are routed to native
services. Script invocation remains unavailable until an engine is connected.
The Xt timeout uses the original 100 ms default and configured interval semantics.

The first Solaris clock regression failed because the new output adapter called
native `clock_gettime` with the compatibility `CLOCK_MONOTONIC` id. A same-linkage
probe returned `EINVAL`, while a probe linked directly to libsolcompat used its
working wrapper. The native adapter now uses Solaris `gethrtime`, as the existing
regexp adapter already did; [the Solaris contract](https://docs.oracle.com/cd/E19455-01/806-0627/6j9vhfmt5/index.html)
specifies monotonic nanoseconds. This changes no shared library or guest package.

The date/time test covers documented OLE examples, Gregorian leap validation,
calendar fields beyond 32-bit `time_t`, fractional spans and an advancing clock.
The timer regression covers original XML roundtrip, interval/offset, daily rollover,
closed-world eligibility, enable/disable, rescheduling, one-shot variable actions,
and plugin-context cleanup. The CDE fixture fired a real wire action with CRLF,
showed one-shot/periodic notes, stopped connected-only actions on disconnect and
continued active-closed actions.

A receive-ordering regression failed before the callback boundary fix and passed
afterward. Native note/echo output now terminates a pending normal line before
printing, following original `DisplayMsg` behavior (with the keep-commands-on-line
exception). A timer-note fixture verified that this triggers and omits a pending
prompt before displaying the note. Complete input/output presentation and Lua
reentrancy remain part of the remaining integration work.

## Grouped Solaris regression checkpoint

The Solaris 7 SPARC build at `41540b1` passed all 14 binaries built by
`port/tests/build-solaris.sh` in the isolated QEMU guest. This includes the
original Telnet/ANSI/MCCP receive tests, world/XML round trips, trigger and
timer dispatch, command execution, and the Lua runtime and utility tests.
The `tcx-colours` test passed on the guest's 8-bit PseudoColor CDE display,
including a full colormap, writable-cell isolation, pixel readback, and
colour reference release. Host Telnet, regexp, and date/time tests also passed.
This checkpoint used emulated SPARC and does not cover physical SS4 or MIDI.
