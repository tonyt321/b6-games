"""Try a B6 app on the PC. Takes the same options as kit.py dev.

  python play.py my-game/main.c --game                       play it in a window
  python play.py my-game/main.c --game --keys "wait:500 shot:title select rand:20000 shot:end"

Window: arrow keys or mouse wheel turn the wheel, Enter is Center, A Previous,
D Next, P Play, Esc Menu. Saves are kept in .b6-saves beside the app.

--keys runs without a window on a clock of its own, much faster than real time.
Words: select, centerhold, next, prev, play, menu, a number of wheel steps such
as 5 or -5, wait:MS, rand:MS (random input) and shot:NAME (NAME.png in --shots).
It ends with an error if the app broke a rule of the player.

This checks behaviour, not speed: the PC is far faster than the player.
"""
import argparse
import ctypes as c
import os
from pathlib import Path
import random
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib

SDK = Path(__file__).resolve().parent
sys.path.insert(0, str(SDK))
import kit  # noqa: E402

CENTER, NEXT, PREVIOUS, PLAY, LEAVE, HOLD = 1, 2, 4, 8, 16, 32
W, H, HOLD_MS = 320, 240, 650
WORDS = {'next': NEXT, 'prev': PREVIOUS, 'play': PLAY}
LOAD = c.CFUNCTYPE(c.c_int, c.c_char_p, c.c_void_p, c.c_uint)
SAVE = c.CFUNCTYPE(c.c_int, c.c_char_p, c.c_void_p, c.c_uint)
SAY = c.CFUNCTYPE(None, c.c_char_p)


def pc_compiler():
    if os.environ.get('B6_CC'):
        return os.environ['B6_CC'].split()
    for name in ('gcc', 'clang'):
        if shutil.which(name):
            return [name]
    if not subprocess.run([sys.executable, '-m', 'ziglang', 'version'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode:
        return [sys.executable, '-m', 'ziglang', 'cc']
    sys.exit('No C compiler for the PC found. The quickest one on any system: python -m pip install ziglang')


class App:
    def __init__(self, args, folder, saves):
        self.saves, self.problems, self.closed, self.now, self.held = saves, [], None, 0, 0
        self.turned = 0
        self.due = None  # when the app wants its next timer event
        library = folder/('app.dll' if os.name == 'nt' else 'app.so')
        shared = [] if os.name == 'nt' else ['-fPIC', '-fvisibility=hidden']
        subprocess.run([*pc_compiler(), '-std=gnu11', '-O1', '-g0', '-Wall', '-Wextra', '-ffreestanding', '-fno-sanitize=all', '-shared', *shared,
                        '-I', str(SDK), str(SDK/'host.c'), str(args.source), '-o', str(library)], check=True)
        self.lib = c.CDLL(str(library))
        self.lib.host_picture.restype = c.POINTER(c.c_ubyte)
        near = kit.extra(args.data, kit.DATA, '--data')
        far = kit.extra(args.assets, kit.ASSETS, '--assets')
        # 64-byte aligned, as on the player
        block = c.create_string_buffer(len(near) + 64)
        at = c.addressof(block) + -c.addressof(block) % 64
        c.memmove(at, near, len(near))
        memory = 0 if args.no_memory else (args.memory or 256) << 10
        self.keep = block, far, LOAD(self.load), SAVE(self.save), SAY(self.say), (args.name or args.source.resolve().parent.name).encode()
        if not self.lib.host_open(self.keep[5], int(args.game or args.exclusive), c.c_uint32(memory), c.c_void_p(at), c.c_uint32(len(near)),
                                  far, c.c_uint32(len(far)), c.c_uint32(args.card), int(not args.no_full), *self.keep[2:5]):
            sys.exit('Not enough memory')

    # callbacks of host.c
    def say(self, text):
        text = text.decode()
        if text not in self.problems:
            self.problems.append(text)
            print(f'PROBLEM at {self.now} ms: {text}')

    def record(self, key):
        return self.saves/f'r-{key.decode()}.sav'

    def load(self, key, into, size):
        path = self.record(key)
        data = path.read_bytes() if path.exists() else None
        if data is None or (into and len(data) > size):
            return -1
        if into:
            c.memmove(into, data, len(data))
        return len(data)

    def save(self, key, data, size):
        path = self.record(key)
        if not data:
            if path.exists():
                path.unlink()
            return 0
        self.saves.mkdir(parents=True, exist_ok=True)
        path.write_bytes(c.string_at(data, size))
        return size

    # events, in the order in which the player sends them
    def event(self, now, key=0, delta=0):
        if self.closed is not None:
            return
        self.now = now
        result = self.lib.host_event(c.c_uint32(now), key, delta, c.c_uint32(self.held))
        self.due = now + result if result > 0 else None
        if result < 0 or key == LEAVE:
            self.closed = result
            self.held = 0
            if key != LEAVE:  # the app always gets this one, also when it closes itself
                self.lib.host_event(c.c_uint32(now), LEAVE, 0, c.c_uint32(0))

    def down(self, now, button):
        self.held |= button
        self.event(now, 0 if button == CENTER else button)

    def up(self, now, button, key=0):
        self.held &= ~button
        self.event(now, key)

    def turn(self, now, positions):  # 96 positions are one turn
        self.turned += positions
        unit = self.lib.host_unit()
        steps = int(self.turned/unit)
        self.turned -= steps*unit
        if steps:
            self.event(now, 0, steps)

    def picture(self):
        return bytes(c.string_at(self.lib.host_picture(), W*H*3))

    def png(self, path):
        raw = self.picture()
        rows = b''.join(b'\0' + raw[y*W*3:(y+1)*W*3] for y in range(H))
        part = lambda kind, data: struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b'\x89PNG\r\n\x1a\n' + part(b'IHDR', struct.pack('>IIBBBBB', W, H, 8, 2, 0, 0, 0)) +
                         part(b'IDAT', zlib.compress(rows)) + part(b'IEND', b''))


def script(app, words, shots, seed):
    dice, clock = random.Random(seed), [1000]

    def wait(ms):
        end = clock[0] + ms
        while app.closed is None and app.due is not None and app.due <= end:
            app.event(app.due)
        clock[0] = end

    def press(button, ms):
        app.down(clock[0], button)
        if button == CENTER and ms >= HOLD_MS:
            wait(HOLD_MS)
            app.event(clock[0], HOLD)
            wait(ms - HOLD_MS)
            app.up(clock[0], button)
        else:
            wait(ms)
            app.up(clock[0], button, CENTER if button == CENTER else 0)
        wait(60)

    def turn(steps):
        for _ in range(abs(steps)):
            app.turn(clock[0], app.lib.host_unit()*(1 if steps > 0 else -1))
            wait(20)

    app.event(clock[0])
    for word in words.split():
        if app.closed is not None:
            print(f'The app closed itself before "{word}".')
            break
        kind, _, value = word.partition(':')
        if word == 'select':
            press(CENTER, 80)
        elif word == 'centerhold':
            press(CENTER, 800)
        elif word in WORDS:
            press(WORDS[word], 80)
        elif word == 'menu':
            app.event(clock[0], LEAVE)
        elif kind == 'wait' and value.isdigit():
            wait(int(value))
        elif kind == 'shot' and value:
            app.png(shots/(value + '.png'))
        elif kind == 'rand' and value.isdigit():
            end = clock[0] + int(value)
            while clock[0] < end and app.closed is None:
                pick = dice.random()
                if pick < .5:
                    turn(dice.randint(-6, 6))
                elif pick < .75:
                    press(CENTER, dice.choice((30, 80, 300, 900)))
                elif pick < .85:
                    press(dice.choice((NEXT, PREVIOUS, PLAY)), dice.choice((30, 200)))
                wait(dice.randint(0, 400))
        elif word.lstrip('+-').isdigit():
            turn(int(word))
        else:
            sys.exit(f'Unknown word "{word}" in --keys')
    if app.closed is None:
        app.event(clock[0], LEAVE)
    print(f'{app.lib.host_frames()} pictures in {(clock[0] - 1000)/1000:.1f} s of app time, {len(app.problems)} problems')


def window(app, name, scale):
    try:
        import tkinter as tk
    except ImportError:
        sys.exit('The window needs tkinter. On Ubuntu and Debian: sudo apt install python3-tk. --keys works without it.')
    try:
        root = tk.Tk()
    except tk.TclError:  # some programs set these for all others, to a folder with their own version
        if not any(os.environ.pop(name, None) for name in ('TCL_LIBRARY', 'TK_LIBRARY')):
            raise
        root = tk.Tk()
    root.title(name)
    root.resizable(False, False)
    view = tk.Label(root, borderwidth=0)
    view.pack()
    start, held, state = time.monotonic(), {}, {'frames': -1, 'image': None}
    now = lambda: int((time.monotonic() - start)*1000) + 1000
    keys = {'Return': CENTER, 'space': CENTER, 'd': NEXT, 'a': PREVIOUS, 'p': PLAY}

    def pressed(e):
        if e.keysym in ('Left', 'Up', 'Right', 'Down'):
            app.turn(now(), -6 if e.keysym in ('Left', 'Up') else 6)
        elif e.keysym == 'Escape':
            app.event(now(), LEAVE)
        elif e.keysym in keys:
            button = keys[e.keysym]
            if button in held:  # X11 repeats a held key as release and press
                if held[button].get('ending'):
                    root.after_cancel(held[button].pop('ending'))
                return
            held[button] = {'since': now(), 'sent': False}
            app.down(now(), button)

    def released(e):
        button = keys.get(e.keysym)
        if button in held and not held[button].get('ending'):
            held[button]['ending'] = root.after(15, finish, button)

    def finish(button):
        sent = held.pop(button)['sent']
        app.up(now(), button, CENTER if button == CENTER and not sent else 0)

    def tick():
        t = now()
        centre = held.get(CENTER)
        if centre and not centre['sent'] and t - centre['since'] >= HOLD_MS:
            centre['sent'] = True
            app.event(t, HOLD)
        if app.due is not None and t >= app.due:
            app.event(t)
        if app.lib.host_frames() != state['frames']:
            state['frames'] = app.lib.host_frames()
            state['image'] = tk.PhotoImage(data=b'P6 320 240 255\n' + app.picture()).zoom(scale)
            view.configure(image=state['image'])
        hz = app.lib.host_tone()
        if hz:
            root.title(f'{name}   tone {hz} Hz')
        if app.closed is not None:
            root.destroy()
        else:
            root.after(4, tick)

    root.bind('<KeyPress>', pressed)
    root.bind('<KeyRelease>', released)
    root.bind('<MouseWheel>', lambda e: app.turn(now(), 6 if e.delta < 0 else -6))
    root.bind('<Button-4>', lambda e: app.turn(now(), -6))
    root.bind('<Button-5>', lambda e: app.turn(now(), 6))
    root.protocol('WM_DELETE_WINDOW', lambda: app.event(now(), LEAVE))
    app.event(now())
    tick()
    root.mainloop()


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    kit.options(parser)
    parser.add_argument('--keys', help='run this script instead of opening a window')
    parser.add_argument('--shots', type=Path, default=Path('shots'), help='folder for the shot: pictures (default shots)')
    parser.add_argument('--seed', type=int, default=1, help='for rand:')
    parser.add_argument('--saves', type=Path, help='folder for saves. --keys starts without any unless you name one')
    parser.add_argument('--card', type=int, default=200, metavar='KB', help='speed of the pretend card in KB per second for --assets (default 200)')
    parser.add_argument('--no-memory', action='store_true', help='pretend that the player has no work memory to spare')
    parser.add_argument('--no-full', action='store_true', help='pretend that full screen is not available')
    parser.add_argument('--scale', type=int, default=2, help='window size, 1 to 4')
    args = parser.parse_args()
    try:
        folder = Path(tempfile.mkdtemp())
        app = None
        try:
            saves = args.saves or (folder/'saves' if args.keys else args.source.resolve().parent/'.b6-saves')
            app = App(args, folder, saves)
            if args.keys:
                script(app, args.keys, args.shots, args.seed)
            else:
                window(app, args.name or args.source.resolve().parent.name, min(4, max(1, args.scale)))
            if app.problems:
                sys.exit(1)
        finally:
            if app and os.name == 'nt':  # Windows does not delete a library in use
                import _ctypes
                _ctypes.FreeLibrary(app.lib._handle)
            shutil.rmtree(folder, ignore_errors=True)
    except subprocess.CalledProcessError:
        sys.exit('The app did not build. The messages above say why.')
    except (ValueError, OSError) as e:
        sys.exit(str(e))


if __name__ == '__main__':
    main()
