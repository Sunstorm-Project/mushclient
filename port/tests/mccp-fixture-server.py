#!/usr/bin/env python3
"""Credential-free MCCP peer on host loopback, for QEMU user networking."""
import argparse,socket,time,zlib
parser=argparse.ArgumentParser()
parser.add_argument('--version',type=int,choices=(1,2),default=2)
parser.add_argument('--port',type=int,default=4058)
parser.add_argument('--logging',action='store_true',help='include a line omitted by the logging fixture')
args=parser.parse_args()
option=85 if args.version==1 else 86
with socket.socket() as listener:
    listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
    listener.bind(('127.0.0.1',args.port));listener.listen(1);listener.settimeout(90)
    print('READY loopback MCCP',args.version,flush=True)
    with listener.accept()[0] as peer:
        peer.settimeout(60);peer.sendall(bytes([255,251,option]))
        response=b''
        while len(response)<3:
            data=peer.recv(3-len(response));assert data,'client closed during negotiation'
            response+=data
        assert response==bytes([255,253,option]),response
        header=bytes([255,250,option,251 if args.version==1 else 255,240])
        payload=b'Compressed \x1b[31mRuby\x1b[0m.\r\n'+(b'secret\r\n' if args.logging else b'')
        wire=header+zlib.compress(payload)+b'Plain tail.\r\n'
        for byte in wire:
            peer.sendall(bytes([byte]));time.sleep(.005)
        commands=b''
        while b'compressed-action Ruby\r\n' not in commands or b'plain-action\r\n' not in commands:
            data=peer.recv(4096)
            assert data,'client closed before trigger actions'
            commands+=data
        print('PASS MCCP negotiation, compressed trigger and plain suffix actions',flush=True)
