#!/usr/bin/env python3
"""Drive the real X11 key/event loop, not just the session API.

Requires Xvfb and python-xlib. Uses the explicit accelerated diagnostic
clock and SDL dummy PCM sink; neither substitutes a hardware trace.
"""
import os
import subprocess
import sys
import time
from pathlib import Path
from Xlib import X, XK, display
from Xlib.ext import xtest

def main():
    executable, rom = map(lambda p: str(Path(p).resolve()), sys.argv[1:3])
    xv = subprocess.Popen(["Xvfb", "-displayfd", "1", "-screen", "0", "800x600x24", "-nolisten", "tcp", "-ac"], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
    number = xv.stdout.readline().strip()
    if not number.isdigit():
        xv.terminate(); raise RuntimeError("Xvfb failed")
    env = dict(os.environ, DISPLAY=":"+number, SDL_AUDIODRIVER="dummy")
    app = subprocess.Popen([executable, rom, "--diagnostic-fast-clock"], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    try:
        os.environ["XAUTHORITY"]="/dev/null"
        d = display.Display(env['DISPLAY'])
        def find():
            for w in d.screen().root.query_tree().children:
                try:
                    if (w.get_wm_name() or '').startswith('Care Bears - Native'):return w
                except Exception: pass
        def until(predicate, seconds=15):
            end=time.monotonic()+seconds
            while time.monotonic()<end:
                if app.poll() is not None:raise RuntimeError("window exited: "+app.stdout.read())
                value=predicate()
                if value:return value
                time.sleep(.01)
            raise RuntimeError('timeout: '+str(window.get_wm_name() if 'window' in locals() else 'window'))
        window=until(find);window.set_input_focus(X.RevertToParent,X.CurrentTime);d.sync()
        def key(k):
            code=d.keysym_to_keycode(XK.string_to_keysym(k));xtest.fake_input(d,X.KeyPress,code);xtest.fake_input(d,X.KeyRelease,code);d.sync();time.sleep(.06)
        def title():return window.get_wm_name() or ''
        key('Down');key('Return');key('Return') # Learning Zone -> Easy -> selector
        until(lambda:'selection: 0' in title())
        for _ in range(3):key('Right')
        until(lambda:'selection: 3' in title());key('Return');until(lambda:'Enter to begin' in title());key('Return')
        observed=set();deadline=time.monotonic()+30
        while time.monotonic()<deadline:
            t=title()
            if 'feedback artwork' in t:break
            if ' MOVE' in t:
                observed.add(t.split('timed: ')[1].split('/')[0]);key('Down');key('Right')
            else:time.sleep(.02)
            if app.poll() is not None:raise RuntimeError('app exited')
        else:raise RuntimeError('feedback not reached: '+title())
        assert observed==set(map(str,range(6))),observed
        key('Return');key('Down');key('Return');until(lambda:'Enter to begin' in title());key('Escape')
        out=app.communicate(timeout=5)[0];assert app.returncode==0,out
        assert 'Native cartridge PCM audio active' in out and 'Audio output disabled' not in out,out
        import re
        counts=re.search(r'Audio cues: (\d+) music starts, (\d+) effects, (\d+) menu effects, (\d+) menu prompts',out)
        assert counts and int(counts[1])>=6 and int(counts[2])>=18 and int(counts[3])>=6 and int(counts[4])>=6,out
        print('X11 keyboard entry, six automatic rounds, original feedback, replay and SDL PCM transport passed:',counts.group(0))
    finally:
        if app.poll() is None:app.terminate();app.wait(timeout=5)
        xv.terminate();xv.wait(timeout=5)
if __name__=='__main__':main()
