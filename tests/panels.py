"""Exercise real VST windows in a hidden host and an isolated APO tree."""
import contextlib
import io
import sys
import tempfile
import time
import tkinter as tk
import uuid
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from stack import deploy,load_profile
from tools.controls import routes
from tools.scope import Scope


def exercise(folder):
    config = folder/'config'
    config.mkdir()
    (config/'config.txt').write_bytes(b'# Test only\r\n')
    for slug in ('h3','he400se-studio'):
        profile = load_profile(slug)
        profile['chain'][1]['enabled'] = True
        with contextlib.redirect_stdout(io.StringIO()):
            deploy(folder,str(uuid.uuid4()),profile,True,sandbox=True)
    a,b = routes(config)
    first,second = a.path.read_bytes(),b.path.read_bytes()
    root = tk.Tk()
    root.withdraw()

    def fail(*args,**kwargs):
        raise AssertionError(args)

    root.report_callback_exception = fail
    scope = Scope(root,folder)
    scope.pin(a.source)
    scope.edit('Studio')
    m = scope.controls
    m.backups = folder/'backups'
    dock = m.dock
    assert not m.dirty() and dock.editor.stage=='Studio'
    assert dock.editor.width>800
    bus = m.chain.get('Studio','Bus')
    dock.auto.set(True)
    dock.auto_changed()
    p = dock.editor.plugin
    p.e.set(p.q,p.names.index('Snap'),.345)
    until = time.monotonic()+4
    while a.path.read_bytes()==first and time.monotonic()<until:
        root.update()
        time.sleep(.02)
    assert not m.dirty() and m.chain.get('Studio','Snap')==.345
    assert b.path.read_bytes()==second
    dock.apply(True)
    assert a.path.read_bytes()==first
    dock.open('Ember')
    p = dock.editor.plugin
    p.e.set(p.q,p.names.index('Drive'),.33)
    dock.quick()
    assert m.dirty() and m.chain.get('Ember','Drive')==.33
    with patch('tools.mixer.simpledialog.askstring',return_value='1,25'):
        m.number('Studio','Impact','Impacto',0,9,'dB')
    assert abs(m.chain.get('Studio','Impact')*9-1.25)<1e-6
    dock.open('Studio')
    with patch('tools.mixer.simpledialog.askstring',return_value='Teste'):
        dock.save()
    path = m.preset_folder()/'preset-Teste.json'
    dock.apply()
    dock.apply(True)
    assert a.path.read_bytes()==first
    dock.recall(path)
    assert m.dirty() and m.chain.get('Ember','Drive')==.33
    assert m.chain.get('Studio','Bus')==bus
    with patch('tools.mixer.messagebox.askyesno',return_value=True):
        dock.switch(b.source)
    assert not m.dirty() and not dock.auto.get()
    assert m.chain.get('Studio','Bus')!=bus
    for stage in ('Ember','Studio','Ember'):
        dock.open(stage)
        root.update()
        assert dock.editor.stage==stage
    assert b.path.read_bytes()==second and a.path.read_bytes()==first
    scope.close()


if __name__=='__main__':
    with tempfile.TemporaryDirectory() as folder, patch('stack.editor_open',return_value=False), \
            patch('tkinter.messagebox.showerror',side_effect=AssertionError('Panel failed')):
        exercise(Path(folder))
    print('Afterglow panels OK')
