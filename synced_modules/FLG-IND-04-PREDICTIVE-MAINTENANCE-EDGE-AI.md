# FLG Industrial Pillar 04: Predictive Maintenance & Multivariate Anomaly Detection
## Feature Extraction & Detection Pipeline
- Time-Domain & FFT Spectral Features: Extract RMS vibration, kurtosis, peak-to-peak amplitude, motor current draw, and bearing temperature trends rather than raw single-point thresholds.
- Unsupervised Baseline Modeling: Use Isolation Forests, One-Class SVMs, or lightweight Autoencoders to flag multivariate baseline drift before hard alarm limits trip.
- Remaining Useful Life (RUL): Calibrate degradation curves against historical failure logs or survival models to schedule maintenance during planned downtime.
