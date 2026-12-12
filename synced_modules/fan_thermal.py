import sys as _fsys, os as _fos
if _fos.path.expanduser("~/FLG-OS") not in _fsys.path:
    _fsys.path.insert(0, _fos.path.expanduser("~/FLG-OS"))
from flg_virtual_fan import set_fan_mode, get_fan_state, STATE_FILE as FAN_STATE_FILE
from fastapi import FastAPI; app=FastAPI(); @app.get('/')\ndef ok(): return {'belt':'fan_thermal','status':'ONLINE'}
