"""Run on the QEMU host, then connect with mxp-fixture.mcl on the guest."""
import socket

IAC, WILL, WONT, DO, DONT, SB, SE, MXP = 255, 251, 252, 253, 254, 250, 240, 91


def expect(actual, expected):
    if actual != expected:
        raise ValueError(f"Expected {expected!r}, received {actual!r}")


def main():
    with socket.socket() as server:
        server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        server.bind(("127.0.0.1", 4067))
        server.listen(1)
        server.settimeout(90)
        print("Waiting for the MXP client", flush=True)
        peer, _ = server.accept()
        with peer, peer.makefile("rb") as stream:
            peer.settimeout(45)
            peer.sendall(bytes([IAC, WILL, MXP]))
            expect(stream.read(3), bytes([IAC, DO, MXP]))
            peer.sendall(bytes([IAC, SB, MXP, IAC, SE]) +
                         b"\x1b[4z<!EN lamp '&lt;torch&gt;'>Seen: "
                         b"<color fore='#123456'><b>&lamp;</b></color><i>&#33;</i>\r\n")
            expect(stream.readline(), b"mxp-trigger-ok\r\n")
            peer.sendall(b"<u 'plugin veto'>x</u>\x1b[4z<version 'world veto' fore=test>"
                         b"<galleryhidden><gallerymissing>")
            for event in (b"plugin-veto", b"world-veto", b"world-error", b"plugin-error"):
                expect(stream.readline(), event + b"\r\n")
            peer.sendall(b"\x1b[4z<strong>outside <b>inside</b>\r\n"
                         b"next\x1b[4z</strong>\x1b[4z<strong>" + b"x"*1024 + b"\x1b[4z</strong>")
            for enclosed in (b"inside", b"multiline", b"bounded"):
                for handler in (b"world", b"plugin"):
                    expect(stream.readline(), handler + b"-" + enclosed + b"\r\n")
            peer.sendall(b"\x1b[1z<v RoomName>Atrium {north}</v>\r\n")
            for event in (b"world-variable", b"plugin-variable", b"entity-ready", b"north", b"east", b"west"):
                expect(stream.readline(), event + b"\r\n")
            peer.sendall(b"Gate 12 closed\r\ninspect mapper\r\n")
            expect(stream.readline(), b"mapper-ready\r\n")
            # Open-mode VERSION must be ignored. Secure requests reply in wire order.
            peer.sendall(b"<version>\x1b[1z<support COLOR.fore 'color.*' send unknown>"
                         b"<version><support>")
            expect(stream.readline(),
                   b"\x1b[1z<SUPPORTS +COLOR.fore +color.fore +color.back +send -unknown >\r\n")
            expect(stream.readline(),
                   b'\x1b[1z<VERSION MXP="0.5" CLIENT=MUSHclient VERSION="5.07" REGISTERED=YES>\r\n')
            complete = stream.readline()
            if not complete.startswith(b"\x1b[1z<SUPPORTS ") or not complete.endswith(b" >\r\n"):
                raise ValueError(f"Invalid full SUPPORT reply: {complete!r}")
            capabilities = set(complete[len(b"\x1b[1z<SUPPORTS "):-4].split())
            if not {b"+bold", b"+color.back", b"+mxp.off", b"+version", b"+send"} <= capabilities:
                raise ValueError(f"Incomplete advertised capabilities: {complete!r}")
            if capabilities.intersection({b"+strike", b"+image"}):
                raise ValueError(f"Unsupported capability advertised: {complete!r}")
            peer.sendall(b"\x1b[4z<send href='look at torch' hint='Inspect the torch'>Inspect torch</send>\r\n")
            expect(stream.readline(), b"mxp-send-style-ok\r\n")
            # IMAGE follows the upstream bracketed-link behavior without
            # advertising support for inline bitmap rendering.
            peer.sendall(b"\x1b[4z<image url='https://example.invalid/' fname='torch.png'>\r\ninspect image\r\n")
            expect(stream.readline(), b"mxp-image-link-ok\r\n")
            peer.sendall(b"\x1b[4z<mxp off>")
            expect(stream.readline(), b'mxp-stop-ok\r\n')
            peer.sendall(bytes([IAC, DONT, MXP]))
            expect(stream.read(3), bytes([IAC, WONT, MXP]))

        print("Passed MXP negotiation, entity expansion, styled trigger, capability discovery, version, image links and shutdown")


if __name__ == "__main__":
    main()
