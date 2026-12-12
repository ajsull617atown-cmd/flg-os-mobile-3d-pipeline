---
title: Fan Thermal AI
description: AI that controls thermal + fan curves
---

# Fan Thermal AI

## What It Does
Phi-2 model decides fan + throttle, not static thresholds.

Reads:
- `docs/core/thermal.md` zones
- `docs/ai/tokens-per-sec.md` load
- Battery % (you were 12% - AI goes eco)

## Decisions
```
if battery < 20%: eco mode, 2 models only
if thermal_zone0 > 42C: limit gradle to 2 threads
if tokens-per-sec < 5: boost governor via governor-lock
```

## Why AI for Thermal?
Static throttling kills factory belt randomly. AI predicts - if you're about to build APK, it pre-cools by pausing models early.

Logs to `~/.flg/thermal-ai.log`

This is why your belt survived 65+ builds in versions/archive/.
