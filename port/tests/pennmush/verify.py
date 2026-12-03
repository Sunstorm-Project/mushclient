from pathlib import Path
import socket,time,json,sys
if len(sys.argv)<2:raise SystemExit('Usage: verify.py PRIVATE_WORK_DIRECTORY [--shutdown]')
base=Path(sys.argv[1]).resolve()
creds=json.loads((base/'credentials.json').read_text())
class Session:
 def __init__(self):
  self.s=socket.create_connection(('127.0.0.1',4201),5);self.s.settimeout(.35);self.read()
 def read(self):
  data=b''
  while True:
   try:
    part=self.s.recv(65536)
    if not part:break
    data+=part
   except TimeoutError:break
  return data
 def send(self,line):
  self.s.sendall(line.encode()+b'\r\n');time.sleep(.2);return self.read()
 def login(self,admin=False):
  name=creds['admin' if admin else 'player'];password=creds['admin_password' if admin else 'player_password']
  reply=self.send('connect '+name+' '+password)
  if b'Solaris Test Atrium' not in reply:raise RuntimeError('Login failed')
  return reply
 def close(self):self.s.close()
if '--shutdown' in sys.argv:
 admin=Session();admin.login(True);admin.send('@shutdown');admin.close();print('Requested clean PennMUSH shutdown');raise SystemExit
player=Session();transcript=[]
def checked(command,expected):
 reply=player.send(command)
 if expected not in reply:raise RuntimeError('Failed '+command+': '+repr(reply))
 transcript.append('> '+command+'\n'+reply.decode('utf-8','replace'))
player.login()
checked('look',b'brass lantern')
checked('look brass lantern',b'Object descriptions are working.')
checked('north',b'The gallery is ready')
checked('south',b'Solaris Test Atrium')
checked('say SOLARIS_SESSION_TEST',b'SOLARIS_SESSION_TEST')
checked('think ansi(hr,ANSI_TEST_RED)',b'\x1b[')
checked('QUIT',b'Thank you for visiting.')
player.close();(base/'session-transcript.txt').write_text('\n'.join(transcript))
print('PASS: player login, room descriptions, object, north/south movement, speech, ANSI and logout')
