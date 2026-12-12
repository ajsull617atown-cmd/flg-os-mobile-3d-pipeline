from fastapi import FastAPI; app=FastAPI(); @app.get('/')\ndef ok(): return {'belt':'fan_thermal','status':'ONLINE'}
