# Solaris functionality audit

Baseline: original MUSHclient source through upstream commit
`0f3064d2ca58e24b38399a8a1ecd3e3253e1a4d9`. This is a working audit, not a
claim of complete API coverage. A compiled function or loaded definition does
not establish functional parity. The distribution package remains disabled.

| Area | Original source | Native port state / remaining work |
| --- | --- | --- |
| World XML | `xml/`, `scriptingoptions.cpp` | Original whole-world loader, regular/plugin includes and original serializers connected. Options, aliases/triggers/variables, palettes, timers, macros, keypad and printing-style sections roundtrip in focused tests. Native path handling preserves Solaris case sensitivity. Macro/keypad execution and printing remain separate pending features. Whole-world Save UI remains disabled pending complete lossless-world acceptance. |
| Connections | `worldsock.cpp`, `doc.cpp` | Native nonblocking IPv4 TCP boundary works. TLS, proxies, compressed receive/inflate and complete connection lifecycle remain. MCCP explicitly declined. |
| Telnet | `telnet_phases.cpp` | Original negotiation handlers active for supported options; NAWS/TTYPE tested. Native hooks reach the original world plugin dispatcher, including binary subnegotiation. Full charset conversion and dynamic terminal geometry remain. |
| Output and ANSI | `ansi.cpp`, `Line.cpp`, `doc.cpp`, `OtherTypes.h` | Original ANSI/style/line and AddToLine wrapping active; packet-split regressions and native colour/style/word-wrap rendering checked. Original Note/Tell and newline colour selection share the output model with note/echo delivery. Saved MUD ANSI state is isolated from note/trigger styles. Reflow, full display processing, text selection/search/copy, output fonts and notifications remain. |
| MXP / Pueblo | `mxp/` | Parsing, entities, tags, hyperlinks, menus, action dispatch and rendering remain; current hooks do not implement MXP. |
| Aliases / variables | `evaluate.cpp`, `scripting/methods/` | Original evaluator/sender/variables and Lua named/inline alias scripts active. Original Lua variable get/set/delete/list wrappers and loaded plugin alias contexts tested. Remaining management APIs and UI remain. |
| Triggers | `evaluate.cpp`, `ProcessPreviousLine.cpp`, `doc.cpp` | Original sequence dispatcher active: actions, colour/style matching, restyling, omission/replacement, multiline, keep-evaluating and one-shot cleanup tested. Original Lua named callbacks pass wildcard/style tables in the live app. Deferred-script style globals, audio and full receive/plugin callbacks remain. |
| Timers | `timers.cpp`, `TimerWnd.cpp`, `mcdatetime.cpp` | Original queue and world scheduling/actions active: interval/offset, at-time, enable/disable, active-closed, XML roundtrip, one-shot and plugin-context handling tested. Original Lua named callbacks work in the live app; missing-script one-shot skip behavior is preserved. |
| Command input | `sendvw.cpp`, `doc.cpp` | Basic input/clipboard, stacking, aliases and speedwalk work. History, auto-say, macros, accelerators/keypad, completion and full editing behavior remain. |
| Mapping | `mapping.cpp`, `lua/mapper.lua` | Original speedwalk direction/expansion/reversal active. Mapper recording/editor, databases and graphical mapper dependencies remain. |
| Scripting | `scripting/`, `lua/` | Exact Lua 5.1.4 VM/configuration and original parse/lookup/dispatch, file startup/reload and named callbacks active. Initial world wrappers cover Execute, sender APIs, variables, numeric/text options, world lookup/userdata and note/print output. Open/connect/disconnect/close events and repeated reload are tested in the native app. Remaining API bindings, focus/save/MXP event delivery, modules, debugger and preferences remain. Windows Active Scripting languages need an explicit compatibility solution; availability must not be silently equated with Lua. |
| Plugins | `plugins.cpp`, `xml/`, `scripting/` | Original XML loader, validation, includes, Lua engine setup, sequence insertion, install/list-change/close callbacks and variable state save/restore connected. Native world includes load plugins, with connect/disconnect delivery and queued startup notes. Original callback counts, veto/request handling and chained returns tested. Original names/table remain together to avoid cross-unit initialization dependence. Original identity, load/reload/unload, enable/disable, variable access, support/installed checks, SaveState, broadcasts and Lua inter-plugin calls connected and tested. Plugin info/list and remaining APIs, package resources, state-folder chooser/preferences and plugin manager UI remain; available world APIs still limit which plugins can run. |
| MSP and audio | `plugins/msp.xml`, `scripting/methods/methods_sounds.cpp` | Bundled MSP is a VBScript trigger plugin calling `world.Sound`; it is not a separate native MSP engine. Plugin/script execution and sound playback remain. Native audio must preserve channel, loop, stop, volume, pan, file/memory and background-play contracts where supported. |
| Graphics / miniwindows | `miniwindow.cpp`, `scripting/methods/methods_miniwindows.cpp` | Native rendering, image decoding, fonts, primitives, clipping, blending/filtering, hotspots, mouse events, positioning/layering and API bindings remain. Original pixel algorithms should be reused where portable. |
| Logging | `doc.cpp`, `scripting/methods/methods_logging.cpp` | Complete plain/HTML/raw log lifecycle, timestamps/preambles and options remain; a file-write hook alone is not logging parity. |
| Notepads / panes / infobar | `scripting/methods/methods_notepad.cpp`, `methods_panes.cpp`, `methods_infobar.cpp` | Basic native notepad append/replace/fresh adapters exist. Full editing/save/search APIs, secondary panes and infobar remain. |
| Chat and UDP | `chatsock.cpp`, `chatlistensock.cpp`, `scripting/methods/methods_udp.cpp` | Chat protocol/listener, transfers, callbacks, configuration and UDP services remain. |
| Utilities / data | `scripting/methods/methods_database.cpp`, `methods_arrays.cpp`, `methods_spellchecker.cpp`, `methods_utilities.cpp` | Original bundled Lua `rex`, `bit`, LPeg and compression/encoding/hash/split utility modules connected. Native `utils.readdir` returns file metadata; unavailable Solaris creation/archive/system attributes are omitted. SQLite, arrays, spell checking, remaining utility API/module coverage and native file/dialog adapters remain to be audited and connected. |
| Desktop UI | original resource repository, native Motif shell | Original menu hierarchy active with unsupported actions disabled. Preferences/configuration editors, toolbars/icons, help, session/multiple-world management and other dialogs remain. |
| Qualification | `port/tests/`, native build recipe | Focused host and Solaris/QEMU core tests exist. Full feature acceptance, packaging and physical SPARC testing remain. Physical machine testing requires the user's later authorization. |

## Implementation order

Continue connecting original output/style/receive behavior first, then trigger
runtime and timers, then Lua/plugin integration. Audio/MSP and graphics stay
explicit parity requirements; their engine and platform dependencies determine
when they can be exercised end to end. This order is not permission to remove
features or replace original document formats and engines.
