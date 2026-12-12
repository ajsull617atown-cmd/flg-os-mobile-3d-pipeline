"""FLG-OS service scaffold; feature implementation pending."""
from fastapi import FastAPI

app = FastAPI(title="FactoryLine Gaming OS - Thermal and fan integration")

@app.get("/")
def root():
    return {
        "belt": "fan-thermal",
        "status": "SCAFFOLD",
        "feature_implemented": False,
        "message": "Health endpoint available; feature wiring pending."
    }

@app.get("/health")
def health():
    return {
        "belt": "fan-thermal",
        "process": "responding",
        "feature_status": "not_implemented"
    }
