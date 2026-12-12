import os
import re

VALID_PREFIXES = ('FLG_', 'Render_', 'Cinema_')
IGNORE_PATTERNS = re.compile(r'^(Screenshot_|image\s*\(|.*_export_canvas)')

def should_ingest_media(filepath: str, conf: float, dark_contrast: float) -> bool:
    name = os.path.basename(filepath)
    if IGNORE_PATTERNS.match(name):
        return False
    if not name.startswith(VALID_PREFIXES):
        return False
    return conf >= 0.60 and dark_contrast > 0.01
