#!/usr/bin/env python3
"""Generate docs/architecture/PLAYBACK_STATES.md directly from PlaybackStateMachine.cpp."""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROW_RE = re.compile(
    r"\{S::(\w+),\s*E::(\w+),\s*(?:S::(\w+)|std::nullopt)\}"
)

STATES = ["Idle", "Loading", "Playing", "Paused", "Buffering", "Ended", "Error"]
EVENTS = [
    "LoadRequested",
    "Loaded",
    "PlayRequested",
    "PauseRequested",
    "BufferingStarted",
    "BufferingEnded",
    "EndReached",
    "ErrorRaised",
    "StopRequested",
    "Reset",
]


def render_markdown(cpp_path: Path) -> str:
    text = cpp_path.read_text(encoding="utf-8")
    matrix: dict[tuple[str, str], str] = {}
    for s, e, target in ROW_RE.findall(text):
        matrix[(s, e)] = target if target else "*(invalid)*"

    if len(matrix) != len(STATES) * len(EVENTS):
        raise RuntimeError(
            f"Expected {len(STATES) * len(EVENTS)} transition rules, parsed {len(matrix)}"
        )

    lines = [
        "# Playback State Machine — Aurora Player *(Provisional Codename)*",
        "",
        "> **Generated file**: Do not edit manually. Regenerate via `python3 tools/scripts/export-playback-states.py`.",
        "",
        "## 1. Transition Matrix (`State × Event -> Result<Transition>`)",
        "",
        "| State \\ Event | " + " | ".join(EVENTS) + " |",
        "|---" * (len(EVENTS) + 1) + "|",
    ]
    for state in STATES:
        row = [f"**{state}**"] + [matrix[(state, ev)] for ev in EVENTS]
        lines.append("| " + " | ".join(row) + " |")

    lines.extend([
        "",
        "## 2. Recovery & Boundary Rules",
        "",
        "- **Error recovery**: Only `LoadRequested` (`-> Loading`) and `Reset` (`-> Idle`) leave `Error`. All other events return `InternalInvalidState`.",
        "- **Ended behavior**: `PlayRequested` replays (`-> Playing`); `LoadRequested` loads the next item (`-> Loading`); `StopRequested` / `Reset` return to `Idle`.",
        "- **Invalid transitions**: Return `Result::err(ErrorCode::InternalInvalidState)` without throwing or mutating state.",
        "",
    ])
    return "\n".join(lines)


def main() -> int:
    repo_root = Path(__file__).resolve().parents[2]
    cpp_path = repo_root / "src/domain/playback/PlaybackStateMachine.cpp"
    doc_path = repo_root / "docs/architecture/PLAYBACK_STATES.md"

    rendered = render_markdown(cpp_path)
    if "--check" in sys.argv[1:]:
        current = doc_path.read_text(encoding="utf-8") if doc_path.is_file() else ""
        if current != rendered:
            print("ERROR: docs/architecture/PLAYBACK_STATES.md is out of sync with PlaybackStateMachine.cpp", file=sys.stderr)
            return 1
        print("PLAYBACK_STATES.md check PASSED.")
        return 0

    doc_path.write_text(rendered, encoding="utf-8", newline="\n")
    print(f"Generated {doc_path.relative_to(repo_root)} ({len(STATES) * len(EVENTS)} transitions).")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
