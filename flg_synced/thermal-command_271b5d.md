---
title: Thermal Command
description: Thermal monitoring APK - 42C throttle control
---

# Thermal Command

## What It Does
Visualizes `docs/core/thermal.md` zones. Shows battery temp, skin temp, throttles.

You saw 17% battery glitch - this APK shows that low battery warning + pauses belt.

## UI
- Red graph = battery temp
- Black background = forge theme
- 42C line = throttle point

## API
Uses `api-reference/thermal/get-stats` and `set-profile`

## Build
```bash
./gradlew :thermal-command:assembleDebug
```
