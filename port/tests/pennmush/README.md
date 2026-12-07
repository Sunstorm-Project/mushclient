# Local PennMUSH integration server

This is a Linux/OrbStack test backend for the Solaris client, separate from the
Solaris build and disabled distribution recipe. It uses upstream PennMUSH
`95ad3511d0410b9e132f140fabc4ca7afec433da`, bundled PCRE2 10.43, and a pinned
Debian base. `build.sh` verifies downloaded source hashes. SQL, translations and
external hostname/TLS helper processes are disabled for this local test setup.

From the MUSHclient repository, with private scratch storage outside the repo:

```
port/tests/pennmush/build.sh /absolute/private/pennmush-work

docker --context orbstack run -d --init --name mushclient-pennmush \
  --restart unless-stopped -p 127.0.0.1:4201:4201 \
  -v mushclient-pennmush-game:/opt/pennmush/game mushclient-pennmush:local
python3 port/tests/pennmush/seed.py /absolute/private/pennmush-work
python3 port/tests/pennmush/verify.py /absolute/private/pennmush-work
```

`seed.py` is a one-time initializer for a new world. It protects the initial One
account, creates SolarisTest, two linked rooms and a brass lantern, and saves
credentials with mode 0600 in the private work directory. It refuses to run when
that credentials file already exists. Do not commit it, generated world files
containing login aliases, or server data. The upstream `restart` script handles
saved database promotion; the Docker volume retains game configuration, data
and logs across container recreation. Startup and shutdown are separate from
rebuilding the image. Back up the volume before replacing an existing world.

The current sample has an atrium, a gallery to its north, a south return exit,
and a brass lantern in the atrium. Tests cover login, room/object descriptions,
movement, speech, ANSI output and logout. A clean shutdown/start followed by the
same tests verifies persistence.

A restricted QEMU guest can reach the host's local server through its existing
SSH connection. Keep this tunnel running (using that guest's SSH key/options):

```
ssh -N -o ExitOnForwardFailure=yes -R 127.0.0.1:4201:127.0.0.1:4201 \
  -p GUEST_SSH_FORWARD_PORT root@127.0.0.1
```

The client uses `127.0.0.1:4201` in either the host or the tunneled guest. Only
loopback is published on the Mac. No physical SPARC system is changed.

```
docker --context orbstack stop mushclient-pennmush
docker --context orbstack start mushclient-pennmush
```

To test a clean game shutdown, temporarily disable the Docker restart policy,
run `verify.py PRIVATE_WORK_DIRECTORY --shutdown`, wait for the container to
exit, start it, restore `--restart unless-stopped`, and run the verification
again. `@shutdown` without changing the policy will cause Docker to restart the
server automatically.

## Native macOS test backend

The pinned PennMUSH archive and bundled PCRE2 also built natively on macOS
using the configure options in the test Dockerfile. Build in a fresh private
directory, set `ip_addr 127.0.0.1` and `use_dns no` in the generated
`game/mush.cnf`, and start the game with `./restart --no-session` from
`game/`. The same seeding and gallery scripts work over the host loopback
listener. The installed Solaris preview completed the Signal Gallery and drew
its current-room marker under CDE after the native game restarted.

## Signal Gallery

From the atrium, go **north**. Look at the **signal prism**, **relay clock**,
and **signal chart**. Type `read chart` for the controls.

| Player command | What to observe |
| --- | --- |
| `scan prism` | A line with ruby, emerald and sapphire in three ANSI colours. The client can match both the words and their style runs. |
| `tune prism emerald` | The prism answers with the chosen resonance. Ruby and sapphire work too. |
| `wind relay` | An immediate acknowledgement followed by a separately queued server pulse. |
| `strike chime` | A fixed MSP cue for `chime.wav`. The gallery Lua plugin plays the supplied waveform when it receives this exact cue. Compatibility with the bundled VBScript MSP plugin is a separate test. |
| `play melody` | A General MIDI piano phrase. The server emits `!!MUSIC(melody.mid)` and the gallery plugin plays the supplied MIDI file. |
| `trace route` | A text map of the two rooms. On a client with miniwindows the gallery plugin draws the route and labels your room. Walk south and north to see the marker move. |
| `read beacon` | A bold beacon in Pueblo output and readable plain text in a text session. |
| `south`, then `north` | Round-trip movement between the existing rooms. |

Keep `gallery.mcl`, `gallery-plugin.xml`, `chime.wav` and `melody.mid` together. Open the world
in MUSHclient and connect using the local test player. The supplied world uses
the QEMU guest's host gateway at `10.0.2.2:4201`. For a host-side client use
`127.0.0.1:4201`. In the gallery, type **gallery run**. The alias scans the prism,
the Lua trigger checks its three colours and sends a tuning command using a
wildcard, a client timer winds the relay, and the server's delayed pulse
completes the run. The plugin reports the result in the output window and its
`gallery_result` variable. The other player commands can be exercised individually.

Install the stations into the existing seeded database using the same private
work directory. The installer records the three object IDs on the gallery and
reuses them on subsequent runs. It requests a database dump and creates a
separate private probe player so the walkthrough can move without moving
SolarisTest.

```sh
python3 port/tests/pennmush/gallery.py /absolute/private/pennmush-work --install
python3 port/tests/pennmush/gallery.py /absolute/private/pennmush-work
```

The Python walkthrough checks the live server responses. The Solaris client
workflow additionally exercises client rendering, plugin callbacks, timers and
playback. MXP negotiation, compressed stream boundaries, TLS, proxies, chat and
UDP need their own protocol peers. The PennMUSH room does not simulate those
network services.

For incoming MXP, run `python3 port/tests/mxp-fixture-server.py` on the QEMU host. Open `mxp-fixture.mcl` with its adjacent `mxp-fixture.xml` on the Solaris guest and connect. The peer checks Telnet negotiation and waits for the Lua trigger to confirm the expanded text, colour and emphasis.

## Pueblo exerciser

Fresh test images enable Pueblo. In a running test world, install the Signal
Gallery first, then run the Pueblo installer. It enables the live option
without a restart. Set `pueblo yes` in the existing game's `mush.cnf` to
retain it across restarts.

Serve the original test artwork over loopback:

```sh
python3 -m http.server 4202 --bind 127.0.0.1 --directory port/tests/pennmush/media
```

In a second terminal, install and verify the exerciser:

```sh
python3 port/tests/pennmush/pueblo.py /absolute/private/pennmush-work --install
```

In MUSHclient, enable **Detect Pueblo** in the world's **MXP/Pueblo** settings
and reconnect. Go north from the atrium if needed. Try `pueblo demo` for
formatted output, `look` and the clickable **south** exit for navigation,
and `pueblo image` for a real Pueblo `IMG SRC` tag. MUSHclient displays
the image URL as a clickable link. A plain Telnet client gets a text fallback.

Type `pueblo media` for clickable chime and General MIDI melody controls.
If the private Canyon fixture is installed, the panel includes it as well.
The links issue the same commands as typing `strike chime`, `play melody`,
and `play canyon`. Install the gallery client fixtures or the MSP plugin with
the matching media files to hear them. The installer grants Send_OOB to the
admin-owned fixture chart so it can emit the fixed Pueblo command links.

In a restricted QEMU guest, add this guest forward to the existing user
network arguments, then install the exerciser using its guest-facing URL:

```text
guestfwd='tcp:10.0.2.101:4202-cmd:/usr/bin/nc 127.0.0.1 4202'
```

```sh
python3 port/tests/pennmush/pueblo.py /absolute/private/pennmush-work \
  --install --image-url http://10.0.2.101:4202/gallery.gif
```

Use `pueblo image host` to check the host loopback URL from a host client
when the gallery is configured with the guest URL. The probe checks the
handshake, styling, image tag and URL, movement, and plain-text fallback.
