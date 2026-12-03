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
