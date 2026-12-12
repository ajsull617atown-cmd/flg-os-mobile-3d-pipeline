from fastapi import FastAPI; app=FastAPI(); @app.get('/')\ndef ok(): return {'belt':'thermal_ai','status':'ONLINE'}
