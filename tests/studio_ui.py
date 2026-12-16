"""Exercise the Qt suite with real DLLs and disposable APO profiles."""
import sys
import tempfile
import uuid
import json
from pathlib import Path
from unittest.mock import patch

import numpy as np
from PySide6.QtWidgets import QApplication, QDoubleSpinBox

sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
import stack
from tools.analyzer import analyze
from tools.parameters import groups
from tools.rack import Rack, TITLES
from tools.suite import Suite, Native


def lab(app):
    w=Suite(demo=True)
    assert not w.routes and not w.send.isEnabled() and not w.auto_follow
    assert set(TITLES)==set(stack.PLUGINS)
    for i,item in enumerate(w.rack.stages):
        w.select(i)
        pages=groups(w.name)
        keys=[s[0] for page in pages.values() for s in page]
        assert sorted(keys)==sorted(set(item['params'])-{'Bus','Listen'})
        for j in range(len(pages)):
            w.goto(j)
        w.schedule()
        stages=w.pending[1]
        assert len(stages)==1 and stages[0]['enabled']
        for tone in (False,True):
            d=analyze(stages,tone)
            assert np.isfinite(d['y']).all() and d['delay']>=0
            assert len(d['harmonics'] if tone else d['after'])==(12 if tone else 160)
        dialog=Native(w,item)
        try:
            dialog.show()
            app.processEvents()
            values=dialog.values()
            assert values.keys()==item['params'].keys()-{'Bus'}
            assert all(abs(item['params'][k]-v)<1e-5 for k,v in values.items())
        finally:
            dialog.hide()
            dialog.release()
    w.set_whole(1)
    w.schedule()
    assert w.pending[1]==w.rack.stages
    assert analyze([dict(s,enabled=False) for s in w.rack.stages],False)['change']==0
    w.close()


def exercise(folder):
    config=folder/'config'
    config.mkdir()
    main=config/'config.txt'
    main.write_bytes(b'# Test only\r\n')
    for slug in ('h3','he400se-studio'):
        stack.deploy(folder,str(uuid.uuid4()),stack.load_profile(slug),True,sandbox=True)
    w=Suite(apo=folder,local=folder/'local')
    a,b=w.routes
    w.switch(a)
    initial,second,original=a.path.read_bytes(),b.path.read_bytes(),main.read_bytes()
    dial=w.grid.itemAt(0).widget().findChild(QDoubleSpinBox)
    dial.setValue(3.0)
    assert abs(w.item['params']['Impact']-1/3)<1e-5
    for name in TITLES:
        if name not in ('Atlas','Ember'):
            w.add(name)
    w.move_stage(-1)
    assert w.rack.dirty and a.path.read_bytes()==initial
    w.rack.save('Test')
    snapshot=json.loads((w.rack.presets/'preset-Test.json').read_text())
    assert 'Bus' not in snapshot['chain'][0]['params']
    w.rack.commit()
    assert len(w.rack.stages)==10 and not w.rack.dirty
    w.rack.commit(True)
    assert a.path.read_bytes()==initial
    w.select(0)
    w.remove()
    w.rack.commit()
    assert len(w.rack.stages)==1
    w.rack.commit(True)
    w.rack.preset(snapshot)
    assert len(w.rack.stages)==10
    assert b.path.read_bytes()==second and main.read_bytes()==original
    a.path.write_bytes(initial+b'\r\n')
    try:
        w.rack.commit()
    except ValueError:
        pass
    else:
        raise AssertionError('Stale draft was accepted')
    w.load(b)
    w.close()


if __name__=='__main__':
    app=QApplication([])
    app.setStyle('Fusion')
    lab(app)
    with tempfile.TemporaryDirectory() as tmp,patch('stack.editor_open',return_value=False):
        exercise(Path(tmp))
    print('OK Afterglow: 10 panels, DSP, edits, presets, undo, conflicts and isolation.')
