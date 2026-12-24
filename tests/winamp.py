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

def diagnose():
    import ctypes
    from ctypes import wintypes
    u = ctypes.windll.user32
    def text(h, f):
        b = ctypes.create_unicode_buffer(200); f(h, b, 200); return b.value
    found = []
    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def each(h, _):
        pid = wintypes.DWORD(); u.GetWindowThreadProcessId(h, ctypes.byref(pid))
        if pid.value == app.pid and (u.IsWindowVisible(h) or text(h, u.GetWindowTextW)):
            found.append(f'{text(h, u.GetClassNameW)}|{text(h, u.GetWindowTextW)}|{"visible" if u.IsWindowVisible(h) else "oculta"}')
        return True
    u.EnumWindows(each, 0)
    say('ventanas: ' + ' ; '.join(found)[:900])
    m = subprocess.run(['powershell', '-c', f'(Get-Process -Id {app.pid}).Modules.ModuleName -match "^(dsp|out|in|gen)_|juce" -join ","'], capture_output=True, text=True)
    say('modulos: ' + (m.stdout + m.stderr)[:600])
    for f in (pathlib.Path(os.environ['APPDATA']) / 'Winamp' / 'winamp.ini', pathlib.Path(sys.argv[2]).parent / 'winamp.ini', pathlib.Path(sys.argv[2]).parent / 'paths.ini'):
        if f.exists(): say(f'{f}: ' + ' | '.join(f.read_text(errors="replace").splitlines())[:900])

server = socket.create_server(('0.0.0.0', 7700))
server.settimeout(45)
app = subprocess.Popen([sys.argv[2], os.path.abspath('tone.wav')] if real else sys.argv[1:3], stdout=subprocess.PIPE, text=True)
def pass_setup():
    """Pulsa Next/Finish en el asistente de primer uso de Winamp."""
    import ctypes
    from ctypes import wintypes
    u = ctypes.windll.user32
    u.PostMessageW.argtypes = [wintypes.HWND, wintypes.UINT, wintypes.WPARAM, wintypes.LPARAM]
    kind = ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def text(h):
        b = ctypes.create_unicode_buffer(200); u.GetWindowTextW(h, b, 200); return b.value.replace('&', '')
    log = []
    for _ in range(25):
        time.sleep(1)
        dialogs, buttons = [], []
        def top(h, _):
            if u.IsWindowVisible(h) and 'Setup' in text(h) and 'Winamp' in text(h): dialogs.append(h)
            return True
        u.EnumWindows(kind(top), 0)
        if not dialogs:
            if log: break
            continue
        def child(h, _):
            if u.IsWindowVisible(h) and u.IsWindowEnabled(h) and text(h): buttons.append((text(h), h))
            return True
        u.EnumChildWindows(dialogs[0], kind(child), 0)
        pick = next((b for want in ('Finish', 'Next', 'OK', 'Close') for b in buttons if b[0].strip(' >').startswith(want)), None)
        log.append(pick[0] if pick else str([b[0] for b in buttons]))
        if pick: u.PostMessageW(pick[1], 0x00F5, 0, 0) # BM_CLICK
    say('asistente: ' + ', '.join(log)[:600])

if real: # el asistente relanza Winamp: se cierra todo y se abre uno solo
    pass_setup()
    subprocess.run(['taskkill', '/f', '/im', 'winamp.exe'], capture_output=True)
    time.sleep(2)
    server.close() # olvida las conexiones de los anteriores
    server = socket.create_server(('0.0.0.0', 7700))
    server.settimeout(45)
    app = subprocess.Popen([sys.argv[2], os.path.abspath('tone.wav')], stdout=subprocess.PIPE, text=True)
try:
    try:
        s, _ = server.accept()
    except TimeoutError:
        say(f'no conectó; proceso: {app.poll()}')
        if app.poll() is not None: say(app.stdout.read())
        if real: diagnose()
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
    if real:
        import ctypes
        u = ctypes.windll.user32
        w = u.FindWindowW('Winamp v1.x', None)
        ask = lambda i, v=0: u.SendMessageW(w, 0x400, v, i)
        say(f'Winamp: reproduciendo={ask(104)} posición={ask(105)} ms, lista={ask(124)}, pista={ask(105, 1)} s')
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
