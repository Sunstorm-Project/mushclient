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
