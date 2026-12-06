# Solaris functionality audit

The original source baseline is upstream commit
`0f3064d2ca58e24b38399a8a1ecd3e3253e1a4d9`. The current Solaris preview
exposes all 434 upstream Lua entry-point names. The evidence below covers
the behaviors exercised on the stated builds.

## Solaris 7 SPARC preview 10

Local SVR4 preview `5.07-port1,REV=10` incorporates application source
through `ea0e7edba9c473a7db71e83bb65b39bc2fec2fad`. A clean Solaris 7
SPARCstation 4 QEMU guest installed the package, passed `pkgchk SSTmush`,
and matched the cross-built executable hash. The installed client ran
under the CDE window manager on 1024×768, 8-bit Xsun.

- All 15 target core regression suites passed.
- The installed Lua loopback exercised connection, aliases, timers, trigger
  dispatch and unloading a plugin with a queued one-shot.
- The installed miniwindow checks read back the expected pixels for bold
  oblique text and for a rectangle extending beyond the X11 coordinate range.
- The bundled MSP plugin used the world's configured colours around a cue.
- The three updated Help commands handed their expected URLs to a test
  browser handler.
- The native World Scripting regression kept a saved legacy language on
  accept and cancel, and verified that explicitly selecting Lua started
  the engine, ran a save callback and persisted across reopening.

Package SHA-256:
`db435f75f199620dd2275028affcd800d0f02fd982302f6266c92d57428ee9ca`.

Physical SS4 acceptance, audible audio and MT-32 qualification for this
build, and testing the default CDE browser with the Help URLs remain open.
Windows Active Scripting and native Arrange Icons remain implementation
gaps.

## Solaris 7 SPARC preview 8

Local preview `5.07-port1,REV=8` was built from
`ac910191e53a2497a46440003975954d8c8abc0a` and installed in a disposable
Solaris 7 SPARCstation 4 QEMU guest. The installed binary passed
`pkgchk SSTmush`, resolved `libdga.so.1` from `/usr/openwin/lib`, and
matched the cross-built executable SHA-256. Xsun reported a 1024×768
root window with 8 planes.

| Surface | Preview 8 evidence |
| --- | --- |
| Core | All 15 Solaris SPARC suites passed. A focused regression failed on the previous trigger boundary and passed with preview 8's trigger boundary. |
| Installed client | The loopback world exercised Lua startup, connection, an alias, a timer, and a trigger. During the trigger callback the world unloaded another plugin after confirming that plugin's one-shot trigger had matched the same line. The client completed the callback and continued running. |
| Graphics and MSP | The live fixture loaded the bundled MSP Lua plugin and drew bold oblique miniwindow text with 155 foreground pixels. Playback and the full graphics API require their own checks. |

The local SVR4 package SHA-256 is
`7dc83749f1cb8017c0e12f05ec4dd2340cdb65c45d4302f735af906987667e67`.
Physical SS4 acceptance and a repeatable end-to-end MT-32 recording for
preview 8 remain open. Earlier QEMU MIDI testing verified writes to
`/dev/midi0` and heard MT-32 playback. A separate guest reproduced a
MIDI installer regression involving the PCM device links. Those results
apply to their recorded builds and guests.

Lua is the supported script engine. Windows Active Scripting languages
remain an implementation gap. The Lua function inventory records API
names, while behavior coverage is tracked by individual tests.

### Native window arrangement

Cascade and Tile operate on the visible MUSHclient world windows. Arrange
Icons remains open. The Windows command arranges minimized children within
the MUSHclient frame. CDE gives native top-level windows to the workspace
manager, whose Pack Icons command rearranges the workspace's icons,
including those of other applications. Completing this menu entry requires
a way to arrange only the minimized MUSHclient windows.

## Solaris 7 SPARC preview 3

The installed `5.07-port1,REV=3` executable qualified from
`cb80c8d930ab2fee5af28417f526900259c99ab2` matched the cross-built
binary and passed `pkgchk SSTmush`. The QEMU tests used the emulated
SPARCstation 4 and an 8-bit Xsun display.

| Surface | Verified behavior |
| --- | --- |
| Core | All 15 SPARC regression suites passed. These cover world XML, Lua, Telnet, commands, aliases, triggers, timers, regular expressions, and the bundled Lua modules. |
| Installed client | A loopback MUD exercised world open, connection, aliases, triggers, and timers. The bundled MSP plugin loaded, and bold italic miniwindow text produced 155 foreground pixels. |
| PennMUSH and MXP | The live gallery exercised ANSI colours, wildcard matching, timer callbacks, and the MSP cue. North and south movement updated the miniwindow room marker. The MXP fixture verified negotiation, entity expansion, styled triggers, and capability discovery. |
| Native desktop | CDE displayed three top toolbar groups containing 29 buttons. At window widths of 970, 575, and 490 pixels the groups occupied one, two, and three rows respectively. Widening restored the original layout. |
| PCM audio | A separate QEMU guest used host SDL output. The emulated CS4231 capture verified loop, stop, and half-volume replay. It peaked at −21.4 dBFS with zero clipped samples. |

The physical SS4 pass and a repeatable end-to-end MT-32 recording remain
open for this preview. The MIDI package's device-link regression is tracked
separately from the earlier successful QEMU MIDI transport checks.

## Earlier installed QEMU preview

The installed executable from `021403e` matched the cross-built SPARC
binary and passed `pkgchk SSTmush`.

| Surface | Verified behavior |
| --- | --- |
| World and Lua integration | A loopback MUD triggered ANSI style callbacks. The original Lua engine ran the world-open, connect, alias, trigger and timer cases. The installed Calculator plugin and Lua modules loaded, and the miniwindow test read back the expected fill pixel. |
| PennMUSH | The installed preview connected to a seeded loopback Signal Gallery. The live game exercised three-colour ANSI triggers, a Lua timer and delayed server pulse, a chime through SDL's dummy driver, and a visible miniwindow marker that followed movement between the Atrium and Gallery. The game persisted through restart. |
| MXP | The client expanded and inspected server entities and elements, reported their attributes and flags, and reflected their deletion. |
| Chat | A MudMaster peer verified name changes, direct messages, group messages, broadcasts and clipboard frames. Lua read native connection details and peer metadata. |
| MSP and audio | The bundled Lua plugin accepted Telnet WILL MSP and opened the nominated WAV after a fragmented cue. SDL's dummy driver verified the lifecycle of looping file and memory slots. |
| Desktop | The preview's CDE regression verified secondary-window history, Lua accelerators, local scrolling, and focus inside the shared world. |

The final physical SS4 pass remains open for this preview. Earlier physical
evidence below applies to its recorded revision. Audible MT-32 playback remains a separate check.

## Solaris 7 shared runtime qualification

The installed `58e7377` preview passed `pkgchk SSTmush` and ran on an 8-bit
Xsun display after a Solaris 7 QEMU reboot. The executable resolved OpenSSL
3.6.2, libsolcompat and libgcc from `/opt/sst/lib`. PRNGD created the system
and SSH jail sockets during startup, and OpenSSH 10.3p1 accepted a new session.
The loopback world exercised connection and Lua callbacks, aliases, triggers,
timers, bundled MSP plugin loading, and miniwindow text and pixel readback.

The native client also completed a TLS world connection with a trusted
certificate for `127.0.0.1` and sent a command. A certificate for a different
IP address and a certificate outside the test trust store each failed before
the world connect callback. These tests used an isolated loopback peer and
the installed client with the shared OpenSSL libraries.

The recent-file menu is populated separately at runtime. Other menu actions
can be disabled when their world, connection or selection requirements are
absent.

The installed miniwindow test exercised raised, etched, bump, sunken, flat,
monochrome and diagonal edges through the original Lua `WindowRectOp` API.
It checked edge and interior pixels, rejected invalid arguments, and exported
the result to BMP. The client rendered the test beneath the CDE window manager
on an 8-bit emulated TCX display.

The installed `abcd7f2` package accepted Telnet MSP and played a fragmented
looping SOUND cue, stopped on Off, and then played a half-volume one-shot.
The emulated CS4231 capture preserved signed stereo samples and measured
a half/full RMS ratio of 0.500 with no clipping. The Solaris syscall trace
showed `/dev/audio` closed for 1.93 seconds between the two cues. This
measurement covers the guest PCM path through the emulated sound chip.

The QEMU qualification used preview runtime packages and retained Solaris
system directory attributes during the upgrade. Physical SS4 testing and
packaged release qualification remain open.

## Historical integration checkpoints

The following rows record implementation checkpoints. Remaining-work notes
in this section describe the corresponding checkpoint and may have been
superseded by later code or qualification.

| Area | Original source | Native port state / remaining work |
| --- | --- | --- |
| World XML | `xml/`, `scriptingoptions.cpp` | Original whole-world loader, regular/plugin includes and original serializers connected. Options, aliases/triggers/variables, palettes, timers, macros, keypad and printing-style sections roundtrip in focused tests. Native path handling preserves Solaris case sensitivity. Macro/keypad execution uses the original command-view routines. The native Print World dialog reads the saved printing styles. Lua ImportXML uses the original XML signature check and document loader with an in-memory input file. ExportXML uses the original individual-object serializers for triggers, aliases, timers, macros, variables and keypad entries. Motif opens worlds through upstream Serialize_World_XML. A full-document save and fresh reopen on Solaris 7 QEMU preserves the tested world ID, endpoint, printing style, variable and executable wildcard alias. Motif Save World Details and Save World Details As dispatch the original save callbacks and serialize plugin state. Solaris resolves Windows separators in XML include paths and preserves the original spelling of regular includes on save. A linked-world regression changes the external alias between save and reopen and verifies that the new definition runs and plugin state is restored. |
| Connections | `worldsock.cpp`, `doc.cpp` | Native nonblocking IPv4 TCP boundary and original MCCP 1/2 receive/inflate loop connected. Compression transitions, fragmented input, stream-end plain suffix, high-ratio output, disable preference and corrupt-stream disconnect tested on host and SPARC. Live CDE socket tests verified both versions through original ANSI, triggers, Lua styled callbacks and transmitted actions. Original MCCP 1 handler now clears negotiation phase before decompressed text, fixing a reproduced first-character loss. Quick Connect creates a separate unsaved world, takes its name, address and port, and connects immediately. Auto Connect and Reconnect On Disconnect use the original SQLite preference keys. File Open keeps existing worlds running in separate CDE shells sharing one Xt event loop. The original WorldList preference drives startup and both startup-list commands. Connect To All Open Worlds connects disconnected worlds across these shells. File > Global Preferences edits the ordered startup world list, with add, remove and move controls. Other global preference pages, TLS and proxies remain. |
| Telnet | `telnet_phases.cpp` | Original negotiation handlers active for supported options; NAWS/TTYPE tested. Native hooks reach the original world plugin dispatcher, including binary subnegotiation. Negotiated NAWS updates follow native output geometry and automatic wrap width. Motif command entry, output, search and clipboard use the world's saved UTF-8 mode. Legacy worlds use the native locale bytes, and UTF-8 worlds convert at the widget boundary. Negotiation retains the original UTF-8 and US-ASCII choices. |
| Output and ANSI | `ansi.cpp`, `Line.cpp`, `doc.cpp`, `OtherTypes.h` | Original ANSI/style/line and AddToLine wrapping active; packet-split regressions and native colour/style/word-wrap rendering checked. Original Note/Tell and newline colour selection share the output model with note/echo delivery. Saved MUD ANSI state is isolated from note/trigger styles. Reflow, full display processing, text selection/search/copy, output fonts and notifications remain. |
| MXP / Pueblo | `mxp/` | Original Lua GetEntity/SetEntity access the custom entity map of the selected world. GetXMLEntity uses the original XML parser for named and numeric values. Original incoming collection phases handle split comments, quotes and entity references. Secure ENTITY definitions share the Lua world map, and named, numeric and nested references feed the display and trigger path. MXP start, stop and set-entity plugin callbacks are connected through the live socket. The original tag table and formatting operations handle bold, italic, underline, headings, HIGH, COLOR, FONT, BR and RESET. Saved styles survive line delivery and respect secure tag closure. Secure VERSION and SUPPORT requests use the original wire format and report available actions and arguments. MXP OFF closes the active session. The original startup, reset and shutdown diagnostics reach Lua for MXP and Pueblo. Close-tag callbacks deliver the enclosed output to world and plugin scripts, preserving hard returns, soft wrapping and the upstream 1000-byte limit. Atomic open tags run the plugin and world Lua veto callbacks. MXP diagnostics reach the world handler and then plugins unless the world handler suppresses the message. Secure VAR/V tags update the world variable and entity maps in the original callback order. General element definitions, links, menus, actions and Pueblo rendering remain. |
| Aliases / variables | `evaluate.cpp`, `scripting/methods/` | Original evaluator/sender/variables and Lua named/inline alias scripts active. Original Lua variable get/set/delete/list wrappers and loaded plugin alias contexts tested. Complete original alias management APIs and Lua wrappers connected, including creation/replacement, options, information, wildcards, groups and cleanup; API-created aliases execute through the original evaluator. The native Variables page adds, edits, renames, deletes and finds world variables. It uses the original XML variable format for files and clipboard transfers, and reads legacy tab-delimited files. The Variables page edits and runs the original world Lua filter. The native Aliases editor adds, edits, renames and deletes aliases, including unnamed aliases, regexps, send destinations, script callbacks, sequence and evaluation flags. Alias sets can be saved, replaced or merged as .mca files. Selected aliases can be copied and pasted as XML. Global Preferences sets the default .mca file for new and opted-in worlds. Reload Defaults reapplies it. Alias lists support the original world Lua filter fields and Move Up/Down sequence groups. Find Next searches visible matches, responses, labels, groups and script names. Grouped tree view remains. |
| Triggers | `evaluate.cpp`, `ProcessPreviousLine.cpp`, `doc.cpp` | Original sequence dispatcher active: actions, colour/style matching, restyling, omission/replacement, multiline, keep-evaluating and one-shot cleanup tested. Original Lua named callbacks pass wildcard/style tables in the live app. Complete original management APIs and Lua wrappers connected, including options, groups, wildcard/info inspection and stop-evaluation control. API-created triggers tested through paragraph dispatch. The Motif Triggers page edits the original world objects, including wildcard and multiline PCRE matching, colour and style conditions, output appearance, routing and sound options. The page supports sequence changes, Lua filtering, XML clipboard transfers, .mct sets and per-world use of a shared default trigger file. Deferred-script style globals, audio and full receive/plugin callbacks remain. |
| Timers | `timers.cpp`, `TimerWnd.cpp`, `mcdatetime.cpp` | Original queue and world scheduling/actions active: interval/offset, at-time, enable/disable, active-closed, XML roundtrip, one-shot and plugin-context handling tested. Original Lua named callbacks work in the live app; missing-script one-shot skip behavior is preserved. Complete original management APIs, typed inspection, reset/options/groups and DoAfter variants connected; API-created timers and delayed commands/notes/speedwalks tested through the scheduler. The native Timers page adds, edits, renames, deletes, enables and resets world timers, including fractional intervals, offsets and daily times. Timer lists support the original Lua filter fields, Find Next, offsets and next-fire durations. The Timers page reads and writes .mci sets, merges or replaces existing timers, and transfers selected timers as XML through the clipboard. Global Preferences sets the default .mci file for new and opted-in worlds, with explicit reload and per-world override. Interval/at-time switches preserve minutes after fixing an upstream copy typo. |
| Command input | `sendvw.cpp`, `doc.cpp` | Original SendCommand, auto-say, history insertion/pruning, sequential and partial recall, auto-repeat and typing-replacement confirmation connected through a native edit boundary. Original command/history Lua APIs, change callbacks, no-echo history rules and send-to-command behavior tested. Actual Motif widget selection/replacement and Up/Down/Alt recall tested in Solaris CDE. Original macro send/replace/insert and normal/Control keypad execution connected. The native Macros configuration page edits named macro text and actions and imports or exports original MUSHclient macro sets (.mcm). Global Preferences stores the original DefaultMacrosFile key. New worlds inherit that set. Existing worlds use their saved use_default_macros flag on open and File > Reload Defaults. Native macro/keypad bindings come from the pinned original accelerator resource. Original Tab completion and Ctrl+Backspace last-word recall/deletion connected, including default/output search, case/spacing/line-limit options and plugin result transformation. Dynamic accelerators, function-name completion, input wrapping/layout and full editing behavior remain. |
| Mapping | `Mapping.cpp`, `lua/mapper.lua` | Original speedwalk expansion, reversal and outgoing direction recording are connected. The Lua mapper methods handle comments, special moves, item lookup and path formatting. Room-name variables add map comments. Mapping failure lines remove the last item using the world’s literal or regexp setting. The native Game > Mapper dialog shows both routes and controls recording, failure matching, backtrack removal, reverse walking, route alias creation, special moves and comments. The general alias editor and graphical mapper remain. |
| Scripting | `scripting/`, `lua/` | Exact Lua 5.1.4 VM/configuration and original parse/lookup/dispatch, file startup/reload and named callbacks active. The original Lua progress module opens a modal Motif dialog with status, percentage and cancel handling. Closing a Lua state releases its progress dialogs. Initial world wrappers cover Execute, sender APIs, variables, numeric/text options, world lookup/userdata and note/print output. Open/connect/disconnect/close events and repeated reload are tested in the native app. The staging script includes all 434 entries in the original Lua world function table. Native focus and MXP events reach the plugin dispatcher, and Motif supplies the interactive Lua debugger. Individual API behavior still needs feature-specific qualification. Windows Active Scripting languages need an explicit compatibility solution; availability must not be silently equated with Lua. |
| Plugins | `plugins.cpp`, `xml/`, `scripting/` | Original XML loader, validation, includes, Lua engine setup, sequence insertion, install/list-change/close callbacks and variable state save/restore connected. Native world includes load plugins, with connect/disconnect delivery and queued startup notes. The Motif drawing areas dispatch `OnPluginWorldOutputResized` after layout through the original plugin callback dispatcher. `OnPluginDrawOutputWindow` receives the first visible line and pixel scroll offset before miniwindow compositing. `OnPluginMouseMoved` and Lua position queries agree during motion, and use the original (-1, -1) leave coordinates. Original callback counts, veto/request handling and chained returns tested. Original names/table remain together to avoid cross-unit initialization dependence. Original identity, load/reload/unload, enable/disable, variable access, support/installed checks, SaveState, broadcasts and Lua inter-plugin calls connected and tested. Original plugin list and all 25 typed plugin-info fields connected and tested. File > Plugins supports installation, descriptions in notepads, enable/disable, reload and removal. Edit and double-click open the installed XML in the world's configured source editor. Saving leaves the loaded plugin active until Reload. The Motif Sort by menu exposes the seven original sort fields, retains selected plugin IDs and saves the sort field and direction. The Motif Plugin Wizard creates plugin XML and the package ships plugin resources. The Motif Plugins dialog displays all seven fields together in its detail view and retains selections by plugin ID when sorting. Column reordering and resizing, and compatibility with plugins that depend on Windows scripting engines remain open. |
| MSP and audio | `plugins/msp.xml`, `scripting/methods/methods_sounds.cpp` | The Solaris build ships a Lua port of the original VBScript MSP trigger plugin. It negotiates Telnet MSP and dispatches music and effects through `world.Sound`. Original Sound API, first-plugin interception, recursion protection, trigger file playback and cancel dispatch are connected to the native shell. SDL2_mixer supplies the frame playback device. The Sunstorm native MIDI backend routes Standard MIDI Files to /dev/midi0. SPARC QEMU device capture verified all 111 SysEx records in Roland’s MTGM.MID with the updated backend. Physical MT-32 playback still needs qualification. The original Lua PlaySound, PlaySoundMemory, StopSound and GetSoundStatus bindings drive ten per-world buffers. QEMU device capture verified overlapping file/memory loops, panning and attenuation, with live adjustment and stop. Main-shell focus gates foreground audio. Focus transitions across secondary windows, codec qualification and execution of the bundled VBScript plugin remain. |
| Graphics / miniwindows | `miniwindow.cpp`, `scripting/methods/methods_miniwindows.cpp` | Lua exposes the original BlendPixel and FilterPixel algorithms, their named constants, colour name conversions and the extended palette. Miniwindows retain RGB backing pixels and use original document dispatch, layout and z-order. WindowInfo, WindowFontList and WindowFontInfo expose geometry, creation metadata and native X font metrics. The Motif pane draws both layers, keyed transparency, lines, clipped font text and rectangle operations (frame, fill, invert, two-colour border and flood fills). WindowWrite exports the original RGB pixels to PNG and 24-bit BMP. Plugins can snapshot a miniwindow into a named image, inspect its dimensions and draw cropped, stretched or colour-keyed copies. The Solaris stretch adapter averages source pixel coverage. Plugins load PNG and BMP files and PNG strings, inspect alpha masks and composite RGBA images with opacity. The native output pane dispatches registered hotspot hover, press, release, cancellation, drag and wheel callbacks, selects X cursors and displays Motif tooltips. WindowBlendImage, WindowFilter and WindowMergeImageAlpha run the original image algorithms over bottom-up BGR scanlines. WindowGradient supports horizontal, vertical and textured fills. WindowTransformImage draws affine-transformed images and supports colour-key transparency. Axis-aligned downscaling averages source coverage. Rotation and shear use pixel-centre sampling. WindowCreateImage and WindowImageOp support eight-row monochrome brushes. WindowCircleOp and WindowArc draw native X shapes, including rounded rectangles, chords and pies. WindowPolygon supports open strokes and closed polygons with alternate or winding fills. WindowBezier supports chained cubic curves. WindowMenu posts native Motif popup menus with nested, checked and disabled items, separators, alignment flags, and text or numeric selection results. All 47 upstream Window-prefixed Lua bindings are exposed. Detailed pen and font parity remains. |
| Logging | `doc.cpp`, `scripting/methods/methods_logging.cpp` | Original OpenLog/CloseLog/FlushLog/WriteLog/IsLogOpen APIs, file-write handling, formatter, command logging, processed-output and note logging, HTML colour formatting and raw receive hook connected. All 14 core suites passed on SPARC; live colored-HTML and raw socket logs were checked for actual content, omission, notes, commands and postamble behavior. Output logging follows original trigger omission decisions. The connection handler now runs the original automatic log startup before connect callbacks. File > Log Session connects native Motif controls and the file chooser to the original retrospective writer. Global Preferences exposes the original log folder, default append and close confirmation options. Full logging acceptance remains. |
| Notepads / panes / infobar | `scripting/methods/methods_notepad.cpp`, `methods_panes.cpp`, `methods_infobar.cpp` | Motif supplies editable notepads with Lua text, save, geometry, font and colour controls. Additional views share the live world. The native infobar supports the original visibility, styled text and clear calls. |
| Chat and UDP | `chatsock.cpp`, `chatlistensock.cpp`, `scripting/methods/methods_udp.cpp` | Original Lua UdpSend, UdpListen, UdpPortList and GetUdpPort wrappers connect to native IPv4 datagram sockets. Plugin-owned listener callbacks run through Xt and the original CallPlugin dispatcher. Listener ports are unsigned and Solaris send failures report native errno values. Original MudMaster and zChat frame encoders and decoders connect to native Xt TCP sessions. Lua can listen, dial, send a framed message, look up peers and disconnect. Incoming calls use the plugin acceptance callback and the original per-world confirmation preference. The native Chat Configuration dialog reuses the saved world name, port and incoming-call options. Chat Sessions provides call, chat, emote and hang-up controls. Message, new-user and disconnect callbacks use original dispatch. Chat display uses the original ANSI note path, world colours, prefix, limits and display veto callback. Chat file send, receive and cancel use the original request/block protocol and SHA-1 checksum messages. The native dialog allows files per peer. Received files are committed without overwriting existing paths. Ping, Peek and Request are available through the native session dialog and original Lua names. Peer lists omit private entries. Request dials valid IPv4 endpoints from a response to an active request. Empty files, remaining chat options and commands are pending. |
| Utilities / data | `scripting/methods/methods_database.cpp`, `methods_arrays.cpp`, `methods_spellchecker.cpp`, `methods_utilities.cpp` | Original bundled Lua `rex`, `bit`, LPeg, `bc` arbitrary-precision arithmetic and compression/encoding/hash/split utility modules connected. Original bc shared precision and process constant lifetime preserved and tested across multiple VMs. Native `utils.readdir` returns file metadata; unavailable Solaris creation/archive/system attributes are omitted. Complete original array methods and 19 Lua array wrappers connected, preserving numeric key ordering, import/export escaping, typed lists and world/plugin scope. Arrays remain available during Lua finalizers and are released with their owner. Original `sqlite3` Lua module connected, including BLOB binding, prepared queries, iterators and scalar/aggregate callbacks; exact large-integer string fallbacks tested. All 21 original database APIs and Lua wrappers connected with bundled SQLite 3.50.1 and its original soundex/FTS3/R-tree/URI build options. Transactions, typed rows, persistence, plugin sharing and cleanup tested on SPARC. The original edit distance and Double Metaphone are available through both the world API and Lua utils. The Motif command pane, notepad, on-send option and four original spell-check Lua APIs use the bundled dictionary and separate per-user SQLite storage. |
| Desktop UI | original resource repository, native Motif shell | Original menu hierarchy active with unsupported actions disabled. Closing, exiting and replacing a world share the native Save/Discard/Cancel decision. The original automatic-save option and variables-only confirmation are connected; canceling a file chooser retains an untitled document. New World and World Properties share the general address settings, including saved proxy, TLS and automatic-save options. Game > Configure > Auto Say edits the prefix, override and evaluation rules. The Keypad page edits all 15 ordinary and 15 Control mappings. Other configuration pages, default-set overrides for colours, triggers, aliases and timers, toolbars/icons, help and further window management remain. |
| Qualification | `port/tests/`, native build recipe | Focused host and Solaris/QEMU core tests exist. On physical Solaris 7 SPARCstation 4 at revision `6ce3685`, a CDE session rendered the toolbar and a Lua miniwindow with text, filled colour swatches and a line on the 1152x900 8-bit TCX. A startup Lua Sound call returned zero and the syscall trace recorded five channel-2 note-on/off pairs written to `/dev/midi0`. This verified the device write path with the existing hardware test runtime. A loopback TCP peer on the physical SS4 offered Telnet MSP, received DO MSP and sent a split `!!MUSIC` cue. The bundled Lua plugin opened the nominated MIDI file and the trace again recorded all five channel-2 note pairs on `/dev/midi0`. The same physical build passed a live loopback MXP exchange covering split entity expansion, styled triggers, plugin/world callbacks, mapper updates, capability/version replies, SEND action and hint metadata, and shutdown negotiation. The 879ace8 preview passed PennMUSH, plugin, MXP and MSP checks in QEMU. A separate 8-bit Solaris 7 snapshot with the QEMU Core Audio IOProc fix completed consecutive system PCM playback and two Lua Sound calls through /dev/audio. In that snapshot a loopback peer also negotiated MSP and sent a fragmented SOUND cue, the Lua plugin opened the specified WAV, and direct file and memory sound slots started and stopped. These checks used the preview binary and a private Solaris SDL runtime. Audible output and full feature acceptance remain open. |
