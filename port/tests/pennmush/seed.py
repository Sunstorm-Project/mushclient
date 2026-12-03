from pathlib import Path
import socket,time,secrets,json,re,sys
base=Path(sys.argv[1]).resolve() if len(sys.argv)==2 else None
if base is None:raise SystemExit('Usage: seed.py PRIVATE_WORK_DIRECTORY')
base.mkdir(parents=True,exist_ok=True)
credentials=base/'credentials.json'
if credentials.exists():raise SystemExit('Credentials already exist; refusing to seed twice.')
for attempt in range(40):
 try:s=socket.create_connection(('127.0.0.1',4201),2);break
 except OSError:time.sleep(.5)
else:raise SystemExit('PennMUSH did not start')
s.settimeout(.3)
def read():
 chunks=[]
 while True:
  try:
   b=s.recv(65536)
   if not b:break
   chunks.append(b)
  except TimeoutError:break
 return b''.join(chunks).decode('utf-8','replace')
transcript=[]
def command(line,secret=False):
 s.sendall(line.encode()+b'\r\n');time.sleep(.25);reply=read()
 transcript.append(('> [private setup command]' if secret else '> '+line)+'\n'+reply)
 return reply
read()
reply=command('connect One')
if not re.search(r'Room Zero|Limbo',reply):raise SystemExit('Initial administrator login failed: '+repr(reply))
creds={'admin':'One','admin_password':secrets.token_hex(12),'player':'SolarisTest','player_password':secrets.token_hex(12)}
credentials.write_text(json.dumps(creds,indent=2)+'\n');credentials.chmod(0o600)
reply=command('@newpassword One='+creds['admin_password'],True)
if 'changed' not in reply.lower():raise SystemExit('Administrator password setup failed: '+repr(reply))
reply=command('@pcreate SolarisTest='+creds['player_password'],True)
m=re.search(r'#(\d+)',reply)
if not m:raise SystemExit('Test player creation failed: '+repr(reply))
player='#'+m.group(1)
reply=command('@dig/teleport Solaris Test Atrium')
m=re.search(r'room number (\d+)',reply)
if not m:raise SystemExit('Atrium creation failed: '+repr(reply))
atrium='#'+m.group(1)
command('@desc here=A quiet test room for the Solaris SPARC MUSHclient port. A north exit leads to the gallery.')
reply=command('@dig Solaris Test Gallery=north;n,south;s')
m=re.search(r'room number (\d+)',reply)
if not m:raise SystemExit('Gallery creation failed: '+repr(reply))
gallery='#'+m.group(1)
command('@desc '+gallery+'=The gallery is ready for movement, alias, and ANSI display tests. The south exit returns to the atrium.')
reply=command('@create brass lantern')
m=re.search(r'#(\d+)',reply)
if not m:raise SystemExit('Lantern creation failed: '+repr(reply))
lantern='#'+m.group(1)
command('@desc '+lantern+'=A small brass lantern. Object descriptions are working.')
command('drop brass lantern')
command('@link '+player+'='+atrium)
command('@tel '+player+'='+atrium)
command('@set '+player+'=ANSI COLOR')
command('@dump')
command('QUIT')
s.close()
# Remove generated credentials from any server reply before retaining diagnostics.
log='\n'.join(transcript)
for value in (creds['admin_password'],creds['player_password']):log=log.replace(value,'[redacted]')
(base/'setup-transcript.txt').write_text(log)
(base/'world.json').write_text(json.dumps({'atrium':atrium,'gallery':gallery,'lantern':lantern,'player':player},indent=2)+'\n')
print('Created two linked rooms, a brass lantern, and SolarisTest. Credentials saved privately.')
