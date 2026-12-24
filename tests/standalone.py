"""Hace de iPad y comprueba la app sin DAW. Uso: standalone.py EJECUTABLE [--tone]
Con --tone (Windows) suena 1 kHz por la salida por defecto y tiene que verse."""
import json, math, os, pathlib, socket, struct, subprocess, sys, time, wave

def folder():
    if sys.platform == 'win32': return pathlib.Path(os.environ['APPDATA'])
    if sys.platform == 'darwin': return pathlib.Path.home() / 'Library'
    return pathlib.Path(os.environ.get('XDG_CONFIG_HOME', pathlib.Path.home() / '.config'))

def say(text):
    print(('::notice::' if os.environ.get('GITHUB_ACTIONS') else '') + text, flush=True)

prefs = folder() / 'Seven Phases Remote' / 'settings.json'
assert not prefs.exists() or os.environ.get('GITHUB_ACTIONS'), 'no se pisan ajustes reales'
prefs.parent.mkdir(parents=True, exist_ok=True)
prefs.write_text(json.dumps({'host': '127.0.0.1'}))

server = socket.create_server(('0.0.0.0', 7700))
server.settimeout(40)
app = subprocess.Popen([sys.argv[1]])
try:
    s, _ = server.accept()
    s.settimeout(5)
    data, state, frames = b'', None, 0

    def read(seconds):
        """Máximo de cada banda en ese tiempo."""
        global data, state, frames
        best, end = [], time.time() + seconds
        while time.time() < end:
            data += s.recv(65536)
            while len(data) >= 5 and len(data) >= 4 + struct.unpack('<I', data[:4])[0]:
                n = struct.unpack('<I', data[:4])[0]
                kind, body, data = data[4:5], data[5:4 + n], data[4 + n:]
                if kind == b'S': state = json.loads(body)
                if kind == b'F':
                    frames += 1
                    v = struct.unpack('<%dh' % body[0], body[1:1 + 2 * body[0]])
                    best = [max(a, b) for a, b in zip(best, v)] if len(best) == len(v) else list(v)
        return [x / 100 for x in best]

    quiet = read(5)
    say(f'conecta; {frames / 5:.0f} cuadros/s; en silencio max {max(quiet):.0f} dB')
    # Una máquina de CI saturada no llega ni a dormir 16 ms: se exige según lo que da.
    t = time.time()
    for _ in range(100): time.sleep(.016)
    possible = min(62, 100 / (time.time() - t))
    say(f'esta máquina da para {possible:.0f} cuadros/s')
    assert frames / 5 > .75 * possible and state
    if '--tone' in sys.argv:
        import winsound
        with wave.open('tone.wav', 'wb') as w:
            w.setnchannels(2); w.setsampwidth(2); w.setframerate(48000)
            w.writeframes(b''.join(struct.pack('<hh', *[int(16000 * math.sin(2 * math.pi * 1000 * i / 48000))] * 2) for i in range(48000)))
        winsound.PlaySound('tone.wav', winsound.SND_FILENAME | winsound.SND_ASYNC | winsound.SND_LOOP)
        read(2)
        heard = read(3)
        winsound.PlaySound(None, 0)
        i = heard.index(max(heard))
        f = state['freqMin'] * (state['freqMax'] / state['freqMin']) ** (i / (state['bands'] - 1))
        say(f'tono: pico {heard[i]:.1f} dB cerca de {f:.0f} Hz')
        assert heard[i] > -30 and 850 < f < 1180
        read(8)
        after = max(read(1))
        say(f'al parar: {after:.0f} dB')
        assert after < heard[i] - 30
    assert app.poll() is None
    say('OK')
finally:
    app.kill()
