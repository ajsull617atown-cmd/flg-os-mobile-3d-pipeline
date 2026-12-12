#!/data/data/com.termux/files/usr/bin/bash
set -Eeuo pipefail

ROOT="$HOME/FLG-OS"
FORGE="$ROOT/flg-vulkan-forge"
TOOLS="$FORGE/tools"
RENDER="$FORGE/renderer"

case "${1:-status}" in
  status)
    python "$RENDER/renderer_status.py"
    ;;

  compile)
    python "$TOOLS/shader_forge.py" compile
    ;;

  learn)
    python "$TOOLS/graphics_learner.py" learn
    ;;

  adaptive)
    python "$TOOLS/thermal_bridge.py"
    python "$TOOLS/adaptive_graphics.py"
    ;;

  thermal)
    python "$TOOLS/thermal_bridge.py"
    ;;

  frames)
    python "$TOOLS/frame_telemetry.py" summary
    ;;

  record)
    shift
    python "$TOOLS/frame_telemetry.py" record "$@"
    ;;

  benchmark)
    shift
    python "$TOOLS/graphics_benchmark.py" "$@"
    ;;

  runtime)
    "$RENDER/run-runtime.sh"
    ;;

  cube)
    command -v vkcube >/dev/null || {
      echo "vkcube is not installed."
      exit 1
    }

    if [ -z "${DISPLAY:-}" ]; then
      export DISPLAY=:0
    fi

    vkcube
    ;;

  report)
    echo "FLG-OS Vulkan report directory:"
    echo "$ROOT/runtime/flg-vulkan/reports"
    echo
    ls -lt "$ROOT/runtime/flg-vulkan/reports" 2>/dev/null | head -15
    ;;

  *)
    echo "FLG-OS GRAPHICS COMMANDS"
    echo "status"
    echo "compile"
    echo "learn"
    echo "adaptive"
    echo "thermal"
    echo "frames"
    echo "record --frame-ms MS --temperature C --variant NAME"
    echo "benchmark VARIANT FRAME_MS [TEMPERATURE_C]"
    echo "runtime"
    echo "cube"
    echo "report"
    exit 2
    ;;
esac
