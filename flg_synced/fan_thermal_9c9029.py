from fastapi import FastAPI; app=FastAPI()
@app.get('/')
def ok(): return {'belt':'fan_thermal','status':'ONLINE'}
