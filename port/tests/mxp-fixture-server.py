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
            peer.sendall(bytes([IAC, DONT, MXP]))
            expect(stream.read(3), bytes([IAC, WONT, MXP]))
            expect(stream.readline(), b"mxp-stop-ok\r\n")
        print("Passed MXP negotiation, entity expansion, styled trigger and shutdown")


if __name__ == "__main__":
    main()
