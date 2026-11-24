#!/usr/bin/env python3
"""Exercise the original native event router through real X11 key events.
Requires Xvfb and python-xlib; no retail timing or audio fidelity claim.
"""
import os
import re
import subprocess
import sys
import time
from pathlib import Path
from Xlib import X, XK, display
from Xlib.ext import xtest


def main():
    executable, rom = map(lambda p: str(Path(p).resolve()), sys.argv[1:3])
    xv = subprocess.Popen(['Xvfb', '-displayfd', '1', '-screen', '0', '800x600x24', '-nolisten', 'tcp', '-ac'], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    app = None
    try:
        number = xv.stdout.readline().strip()
        assert number.isdigit(), 'Xvfb startup failed'
        env = dict(os.environ, DISPLAY=':' + number, SDL_AUDIODRIVER='dummy')
        app = subprocess.Popen([executable, rom, '--diagnostic-fast-clock'], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        os.environ["XAUTHORITY"] = "/dev/null"
        d = display.Display(env['DISPLAY'])
        def find():
            for w in d.screen().root.query_tree().children:
                if (w.get_wm_name() or '').startswith('Care Bears - Original native runtime'):
                    return w
        def until(predicate, seconds=30):
            deadline = time.monotonic() + seconds
            while time.monotonic() < deadline:
                if app.poll() is not None:
                    raise RuntimeError(app.stdout.read())
                value = predicate()
                if value:
                    return value
                time.sleep(.01)
            raise RuntimeError('Timed out waiting for native window state')
        w = until(find)
        w.set_input_focus(X.RevertToParent, X.CurrentTime)
        d.sync()
        def title(): return w.get_wm_name() or ''
        def mode(n): return f'mode 0x{n:x}' in title()
        def key(k):
            code = d.keysym_to_keycode(XK.string_to_keysym(k))
            xtest.fake_input(d, X.KeyPress, code)
            xtest.fake_input(d, X.KeyRelease, code)
            d.sync()
            time.sleep(.06)
        until(lambda: mode(0x1D))
        key('Down'); key('Return')
        until(lambda: mode(0x1A)); key('Return')
        until(lambda: mode(0x1B) or mode(0x1C))
        if mode(0x1C): key('Return')
        until(lambda: mode(0x1B))
        for _ in range(3): key('Right')
        key('Return'); until(lambda: mode(0x13))
        observed = set()
        def feedback():
            t = title()
            m = re.search(r'round (\d+)/6 MOVE', t)
            if m: observed.add(int(m[1]))
            return mode(0x22) or mode(0x1E)
        until(feedback, 90)
        assert observed == set(range(1, 7)), observed
        until(lambda: mode(0x1E))
        # Original replay choice is index zero.
        key('Return'); until(lambda: mode(0x13))
        until(lambda: 'round 1/6 MOVE' in title())
        image = w.get_image(0, 0, 640, 480, X.ZPixmap, 0xffffffff)
        assert len({image.data[i:i+4] for i in range(0, len(image.data), 4)}) > 32, 'Expected rendered cartridge artwork'
        key('Right'); key('Escape')
        out = app.communicate(timeout=5)[0]
        assert app.returncode == 0, out
        assert 'external 0 frontier 0x0' in out, out
        audio = re.search(r'PCM active 1 music (\d+) stops (\d+) pauses (\d+) resumes (\d+) direct (\d+) grouped (\d+) rejected (\d+) errors 0', out)
        assert audio and all(int(v)>0 for v in audio.groups()[:6]), out
        print('X11 original-event keyboard navigation, six rounds, rating, replay, pixel output and movement input passed.')
        print(out)
    finally:
        if app is not None and app.poll() is None:
            app.terminate(); app.wait(timeout=5)
        xv.terminate(); xv.wait(timeout=5)


if __name__ == '__main__':
    main()
