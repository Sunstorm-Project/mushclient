#!/usr/bin/env python3
"""Install or exercise Pueblo support in the private PennMUSH Signal Gallery."""
import argparse
import json
from pathlib import Path
import re
import socket
from urllib.request import urlopen

from gallery import Session, dbref

HOST_IMAGE = "http://127.0.0.1:4202/gallery.gif"


def install(directory, gallery, image_url):
    credentials = json.loads((directory / "credentials.json").read_text())
    admin = Session(credentials["admin"], credentials["admin_password"])
    try:
        admin.send("@config/set pueblo=yes")
        if admin.think("config(pueblo)").lower() != "yes":
            raise RuntimeError("PennMUSH did not enable Pueblo")
        chart = dbref(admin.think(f"get({gallery}/SOLARIS_STATION_CHART)"))
        if admin.think(f"get({chart}/SOLARIS_FIXTURE)") != "chart":
            raise RuntimeError("Signal Gallery chart is missing")
        commands = {
            "PUEBLO_DEMO": (
                "$pueblo demo:@pemit %#=[tagwrap(b,Pueblo exerciser)]%R"
                "[tagwrap(i,Italic text)] / [tagwrap(u,Underlined text)]%R"
                "[tagwrap(pre,Aligned[space(2)]text)]%R"
                "Try LOOK for clickable room exits or PUEBLO IMAGE for the gallery artwork."
            ),
            "PUEBLO_IMAGE": (
                '$pueblo image:@pemit %#=Gallery artwork. '
                f'[tag(img,src="{image_url}",alt="Signal Gallery artwork",width="384")]'
            ),
            "PUEBLO_IMAGE_HOST": (
                '$pueblo image host:@pemit %#=Gallery artwork. '
                f'[tag(img,src="{HOST_IMAGE}",alt="Signal Gallery artwork",width="384")]'
            ),
        }
        for name, command in commands.items():
            admin.send(f"&CMD_{name} {chart}={command}")
            if admin.think(f"get({chart}/CMD_{name})") != command:
                raise RuntimeError("PennMUSH did not save " + name)
        admin.send("@dump")
    finally:
        admin.close()


def enter_gallery(peer):
    room = peer.send("look")
    if b"Solaris Test Atrium" in room:
        room = peer.send("north")
    if b"Solaris Test Gallery" not in room:
        raise RuntimeError("Probe needs to start in the gallery or atrium")
    return room


def require(output, *items):
    for item in items:
        if item not in output:
            raise RuntimeError(f"Missing {item!r} in {output!r}")


def verify(directory, image_url):
    account = json.loads((directory / "gallery-probe.json").read_text())
    player = account["name"]
    plain = Session(player, account["password"])
    try:
        enter_gallery(plain)
        output = plain.send("pueblo image")
        require(output, b"Gallery artwork.")
        if b"<IMG" in output.upper():
            raise RuntimeError("Plain Telnet received an image tag")
    finally:
        plain.close()

    # Negotiate Pueblo before logging in, as a normal Pueblo client does.
    peer = Session.__new__(Session)
    with socket.create_connection(("127.0.0.1", 4201), 5) as sock:
        peer.sock = sock
        sock.settimeout(2)
        require(peer.read(), b"Pueblo 1.10 Enhanced")
        sock.settimeout(0.8)
        response = peer.send('PUEBLOCLIENT 1.10 md5="0123456789abcdef0123456789abcdef"')
        require(response.lower(), b"xch_mudtext")
        peer.send("connect " + player + " " + account["password"])
        if re.sub(rb"<[^>]*>", b"", peer.send("think pueblo(me)")).strip() != b"1":
            raise RuntimeError("PennMUSH did not enter Pueblo mode")
        room = enter_gallery(peer)
        require(peer.send("pueblo demo").lower(), b"<b>pueblo exerciser</b>",
                b"<i>italic text</i>", b"<u>underlined text</u>",
                b"<pre>aligned  text</pre>")
        require(peer.send("pueblo image").lower(), b"<img",
                f'src="{image_url}"'.encode().lower())
        require(peer.send("pueblo image host").lower(), HOST_IMAGE.encode())
        link = re.search(rb'XCH_CMD="(goto #[0-9]+)"[^>]*>south</A>', room, re.I)
        if link is None:
            raise RuntimeError("Missing Pueblo south exit")
        require(peer.send(link[1].decode()), b"Solaris Test Atrium")
        require(peer.send("north"), b"Solaris Test Gallery")
        peer.send("QUIT")
    with urlopen(HOST_IMAGE, timeout=4) as response:
        require(response.read(), b"GIF")
    print("PASS Pueblo handshake, text styles, preformatted text, image URLs, clickable exit, and plain Telnet fallback")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("private_directory", type=Path)
    parser.add_argument("--install", action="store_true")
    parser.add_argument("--image-url", default=HOST_IMAGE)
    args = parser.parse_args()
    if not re.fullmatch(r"http://[a-zA-Z0-9.:-]+/[a-zA-Z0-9._/-]+", args.image_url):
        parser.error("expected a plain HTTP image URL with a filename")
    if args.install:
        world = json.loads((args.private_directory / "world.json").read_text())
        install(args.private_directory, dbref(world["gallery"]), args.image_url)
    verify(args.private_directory, args.image_url)
