"""Hace de iPad para el plugin de Winamp.
winamp.py HOST.exe DLL      Winamp simulado: el cambio de tono se ve cuando suena, no antes
winamp.py --real WINAMP.exe Winamp de verdad tocando un wav de 1 kHz"""
import json, math, os, pathlib, socket, struct, subprocess, sys, time, wave

say = lambda t: print('::notice::' + t, flush=True)
assert os.environ.get('GITHUB_ACTIONS'), 'escribe ajustes: sólo en Actions'
prefs = pathlib.Path(os.environ['APPDATA']) / 'Seven Phases Remote' / 'settings.json'
prefs.parent.mkdir(parents=True, exist_ok=True)
prefs.write_text(json.dumps({'host': '127.0.0.1'}))
real = sys.argv[1] == '--real'
if real:
    with wave.open('tone.wav', 'wb') as w:
        w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100)
        w.writeframes(b''.join(struct.pack('<hh', *[int(16000 * math.sin(2 * math.pi * 1000 * i / 44100))] * 2) for i in range(44100 * 60)))

server = socket.create_server(('0.0.0.0', 7700))
server.settimeout(45)
app = subprocess.Popen([sys.argv[2], os.path.abspath('tone.wav')] if real else sys.argv[1:3], stdout=subprocess.PIPE, text=True)
try:
    try:
        s, _ = server.accept()
    except TimeoutError:
        say(f'no conectó; proceso: {app.poll()}')
        if app.poll() is not None: say(app.stdout.read())
        raise
    s.settimeout(3)
    data, state, seen = b'', None, []
    end = time.time() + 20
    while time.time() < end:
        try: got = s.recv(65536)
        except OSError: break
        if not got: break
        data += got
        while len(data) >= 5 and len(data) >= 4 + struct.unpack('<I', data[:4])[0]:
            n = struct.unpack('<I', data[:4])[0]
            kind, body, data = data[4:5], data[5:4 + n], data[4 + n:]
            if kind == b'S': state = json.loads(body)
            if kind == b'F' and state and body[0] == state['bands']:
                v = struct.unpack('<%dh' % body[0], body[1:1 + 2 * body[0]])
                i = v.index(max(v))
                seen.append((time.time(), state['freqMin'] * (state['freqMax'] / state['freqMin']) ** (i / (body[0] - 1)), v[i] / 100))
    say(f'{len(seen)} cuadros; final: {seen[-1][1]:.0f} Hz {seen[-1][2]:.1f} dB')
    first = [t for t, f, db in seen if 850 < f < 1180 and db > -30]
    assert first, 'no se ve el tono de 1 kHz'
    if not real:
        log, _ = app.communicate(timeout=10)
        began = float(log.split('inicio ')[1].split()[0])
        change = next(t for t, f, db in seen if 3400 < f < 4700 and db > -30)
        say(f'1 kHz a los {first[0] - began:.2f} s; pasa a 4 kHz a los {change - began:.2f} s (suena a los 8.00)')
        assert abs(change - began - 8) < .25 and app.returncode == 0, app.returncode
    say('OK')
finally:
    app.kill()
