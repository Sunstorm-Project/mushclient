`world-menu.rc` is the unchanged `IDR_MUSHCLTYPE` menu block from Nick Gammon's
MUSHclient resource repository, revision
`70f89f275be84b1c2e413ddcb7409461334c1df5`, `MUSHclient.rc` (Git blob
`da72bb566a38316b54f2fdaa978dee26d853e3ea`).

Source: https://github.com/nickgammon/mushclient_resources/blob/70f89f275be84b1c2e413ddcb7409461334c1df5/MUSHclient.rc

The application's existing MUSHclient license applies. `stage-menu.py` translates
this original hierarchy, captions and symbolic command names into a toolkit-independent menu table at
build time. The direct Motif shell consumes that table.
Unsupported commands are disabled; native update handlers enable implemented
commands according to the current world, connection and input selection.

`world-accelerators.rc` is the unchanged `IDR_MUSHCLTYPE` accelerator block
from the same pinned resource and blob above. `stage-input-keys.py` translates
the 82 bindings handled by the original macro/keypad routines to X11 key
symbols and modifiers. Other accelerator actions remain separate integration
work. Keypad navigation aliases preserve physical keypad identity with NumLock
disabled; desktop/window-manager grabs remain controlled by the user's CDE setup.

The same build step stages the MUSHclient function names and signatures from
`scripting/functionlist.cpp`. Help > Functions List displays that table in Motif.
Help Contents, Index and Using Help open the online manual on Solaris.

Tip of the Day embeds the original `tips.txt`. The application preference
database remembers the next tip and whether to show tips at startup. The
`/noauto` launch option also suppresses the startup tip.

Edit Script File uses the world's Edit script with MUSHclient notepad setting.
The built-in editor saves to the original script path. In desktop-editor mode,
Solaris passes the absolute path as one argument to the executable named by
`EDITOR`, with CDE Text Editor as the default.

The native File, World and Activity toolbars follow the button order in
`IDR_MAINFRAME`, `IDR_GAME_TOOLBAR` and `IDR_ACTIVITY_TOOLBAR` from the same
pinned resource. The View menu saves each toolbar's visibility across launches.
The original bitmap strips are used in a fixed top dock.

- `toolbar1.bmp` Git blob `fb166ccb3c299f26d1fd1f59c07a4ee2a74b5571`
- `game_too.bmp` Git blob `74152cf3cb31a81630150bc01a882b8d9b0fc904`
- `activity_toolbar.bmp` Git blob `4b4b31465fc1cd3686fc079c57de4549645bce33`

Motif supplies the toolbar background and bevel colors. The remaining icon
colors use the existing X11 colormap adapter, including on 8-bit displays.

The Context Help toolbar button uses Motif control selection. Controls with
an assigned topic open the corresponding MUSHclient documentation page.
Other controls open the documentation index. Escape dismisses selection.
