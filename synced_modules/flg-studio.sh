#!/data/data/com.termux/files/usr/bin/bash
set -Eeuo pipefail
STUDIO="$(cd "$(dirname "$0")" && pwd)"
SCENE="$STUDIO/projects/main.flgscene.json"
PY="$STUDIO/tools/flg_scene.py"

case "${1:-status}" in
  status|list)
    python "$PY" --scene "$SCENE" "${1:-status}"
    ;;
  add)
    shift
    python "$PY" --scene "$SCENE" add "$@"
    ;;
  transform)
    shift
    python "$PY" --scene "$SCENE" transform "$@"
    ;;
  remove)
    shift
    python "$PY" --scene "$SCENE" remove "$@"
    ;;
  material)
    shift
    python "$PY" --scene "$SCENE" material "$@"
    ;;
  camera)
    shift
    python "$PY" --scene "$SCENE" camera "$@"
    ;;
  validate)
    python "$PY" --scene "$SCENE" status
    ;;
  *)
    echo "Commands: status list add transform remove material camera validate"
    exit 2
    ;;
esac
