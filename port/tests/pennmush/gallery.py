"""Install or verify the repeatable Signal Gallery activities on the local test MUSH."""
import argparse
import json
import os
from pathlib import Path
import re
import secrets
import socket
import time

STATIONS = {
    "prism": ("signal prism", "Ruby, emerald and sapphire facets catch the light. Try SCAN PRISM.", {
        "scan": "$scan prism:@pemit %#=Spectrum: [ansi(hr,Ruby)] / [ansi(hg,Emerald)] / [ansi(hb,Sapphire)]",
        "tune": "$tune prism *:@pemit %#=[switch(lcstr(%0),ruby,Resonance: ruby,emerald,Resonance: emerald,sapphire,Resonance: sapphire,Choose ruby or emerald or sapphire.)]",
    }),
    "clock": ("relay clock", "Two contacts flank a clockwork escapement. Try WIND RELAY, STRIKE CHIME, or PLAY MELODY.", {
        "wind": "$wind relay:@pemit %#=Relay armed.;@wait 1={@pemit %#=Relay pulse: one.}",
        "chime": "$strike chime:@pemit %#=The brass chime rings. [lit(!!SOUND(chime.wav))]",
        "melody": "$play melody:@pemit %#=The relay plays a melody. [lit(!!MUSIC(melody.mid))]",
    }),
    "chart": ("signal chart", "An enamel panel lists the gallery controls. Try READ CHART or TRACE ROUTE.", {
        "read": "$read chart:@pemit %#=Controls: scan prism | tune prism ruby | wind relay | strike chime | play melody | trace route | read beacon",
        "route": "$trace route:@pemit %#=Signal route: Atrium --north--> Gallery --south--> Atrium",
        "beacon": "$read beacon:@pemit %#=Beacon: [tagwrap(B,active)]",
    }),
}

class Session:
    def __init__(self, name, password):
        self.sock = socket.create_connection(("127.0.0.1", 4201), 5)
        self.sock.settimeout(0.3)
        self.read()
        self.send("connect " + name + " " + password)
        if self.send("think name(me)").strip().lower() != name.encode().lower():
            self.sock.close()
            raise RuntimeError("PennMUSH login failed")
    def read(self):
        data = bytearray()
        while True:
            try:
                part = self.sock.recv(65536)
            except TimeoutError:
                break
            if not part:
                break
            data.extend(part)
        return bytes(data)
    def send(self, line):
        self.sock.sendall(line.encode("ascii") + b"\r\n")
        return self.read()
    def think(self, expression):
        return self.send("think " + expression).decode("ascii", "replace").strip()
    def close(self):
        self.send("QUIT")
        self.sock.close()

def dbref(value):
    if not re.fullmatch(r"#\d+", value):
        raise RuntimeError("Expected an existing PennMUSH object ID")
    return value

def install(admin, gallery):
    for key, (name, description, commands) in STATIONS.items():
        attr = "SOLARIS_STATION_" + key.upper()
        ref = admin.think(f"get({gallery}/{attr})")
        if not ref:
            # Reconcile an interrupted creation before allocating another object.
            for location in (gallery, "me"):
                match = admin.think(f"locate({location},{name},n)")
                if re.fullmatch(r"#\d+", match):
                    if admin.think(f"get({match}/SOLARIS_FIXTURE)") != key:
                        raise RuntimeError("Unmarked object already uses station name " + name)
                    ref = match
                    break
            if not ref:
                created = admin.send("@create " + name)
                match = re.search(rb"#(\d+)", created)
                if not match:
                    raise RuntimeError("Could not create " + name)
                ref = dbref(match.group().decode())
                admin.send(f"&SOLARIS_FIXTURE {ref}={key}")
            admin.send(f"&{attr} {gallery}={ref}")
        ref = dbref(ref)
        if admin.think(f"get({ref}/SOLARIS_FIXTURE)") != key or admin.think(f"name({ref})") != name:
            raise RuntimeError("Station reference conflicts with existing content: " + key)
        admin.send(f"@set {ref}=!NO_COMMAND")
        admin.send(f"@desc {ref}={description}")
        for cmd, body in commands.items():
            admin.send(f"&CMD_{cmd.upper()} {ref}={body}")
        if admin.think(f"loc({ref})") != gallery:
            admin.send(f"@tel {ref}={gallery}")
        if admin.think(f"loc({ref})") != gallery:
            raise RuntimeError("Station placement failed: " + name)
    admin.send("@dump")

def probe_account(base, admin, gallery):
    path = base / "gallery-probe.json"
    if path.exists():
        account = json.loads(path.read_text())
    else:
        account = {"name": "Probe" + secrets.token_hex(3), "password": secrets.token_hex(12)}
        with os.fdopen(os.open(path, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "w") as f:
            json.dump(account, f)
    found = admin.think("num(*" + account["name"] + ")")
    if re.fullmatch(r"#\d+", found):
        return account
    created = admin.send("@pcreate " + account["name"] + "=" + account["password"])
    match = re.search(rb"#\d+", created)
    if not match:
        safe = created.replace(account["password"].encode(), b"[redacted]")
        raise RuntimeError("Could not create private gallery test player: " + repr(safe))
    ref = dbref(match.group().decode())
    admin.send(f"@link {ref}={gallery}")
    admin.send(f"@tel {ref}={gallery}")
    admin.send(f"@set {ref}=ANSI COLOR")
    admin.send("@dump")
    return account

def verify(probe, gallery):
    def expect(cmd, *markers):
        result = probe.send(cmd)
        if any(marker not in result for marker in markers):
            raise RuntimeError(f"{cmd!r} returned {result!r}")
    if probe.think("loc(me)") != gallery:
        probe.send("home")
    expect("look", b"signal prism", b"relay clock", b"signal chart")
    expect("read chart", b"Controls: scan prism")
    expect("scan prism", b"\x1b[", b"Ruby", b"Emerald", b"Sapphire")
    expect("tune prism emerald", b"Resonance: emerald")
    expect("tune prism missing", b"Choose ruby")
    reply = probe.send("wind relay")
    deadline = time.monotonic()+6
    while b"Relay pulse: one." not in reply and time.monotonic()<deadline:
        reply += probe.read()
    if b"Relay armed." not in reply or b"Relay pulse: one." not in reply:
        raise RuntimeError("Relay failed to arm and deliver its queued pulse")
    expect("strike chime", b"!!SOUND(chime.wav)")
    expect("play melody", b"!!MUSIC(melody.mid)")
    expect("trace route", b"Atrium --north--> Gallery")
    expect("read beacon", b"Beacon: active")
    expect("south", b"Solaris Test Atrium")
    expect("north", b"Solaris Test Gallery")

if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("private_directory", type=Path)
    parser.add_argument("--install", action="store_true")
    args=parser.parse_args()
    base=args.private_directory
    gallery=dbref(json.loads((base/"world.json").read_text())["gallery"])
    if args.install:
        creds=json.loads((base/"credentials.json").read_text())
        admin=Session(creds["admin"], creds["admin_password"])
        try:
            install(admin,gallery)
            account=probe_account(base,admin,gallery)
        finally:
            admin.close()
    else:
        account=json.loads((base/"gallery-probe.json").read_text())
    probe=Session(account["name"], account["password"])
    try:
        verify(probe,gallery)
    finally:
        probe.close()
    print("PASS gallery objects, ANSI, commands, delayed pulse, MSP text, beacon, route and movement")
