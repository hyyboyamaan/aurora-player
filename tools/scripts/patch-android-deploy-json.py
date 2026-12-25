import json
import sys
from pathlib import Path

path = Path(sys.argv[1])
if path.exists():
    data = json.loads(path.read_text(encoding="utf-8"))
    if data.get("qml-import-paths"):
        data["qml-import-paths"] = ""
        path.write_text(json.dumps(data, indent=3) + "\n", encoding="utf-8")
