---
title: Thermal System
description: FLG OS thermal governor - 42C throttle, 6 zones
---

# Thermal System

## Zones Monitored
- `thermal_zone0` CPU (big)
- `thermal_zone1` CPU (little)
- `thermal_zone2` GPU
- `battery` - main throttle trigger
- `skin` - surface temp

## Throttle Points
- **42C battery** -> limit background builds to 2 threads
- **45C** -> kill AI Nexus models >2B, reduce to 15fps
- **48C** -> pause gradle-pipeline, only Reactor Live runs

## Your Note 20 Ultra
You saw 17% battery glitch earlier - thermal daemon logs to `/data/data/com.termux/files/home/.flg/thermal.log`

```bash
cat /sys/class/power_supply/battery/temp # divide by 10 = C
```

## API
`api-reference/thermal/get-stats` returns JSON with all zones.
