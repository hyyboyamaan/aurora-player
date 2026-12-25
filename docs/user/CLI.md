# Aurora Player Command-Line Interface

Aurora Player supports standard command-line options for launching local media files, directories, and validated network streams.

## Usage

```text
aurora_desktop [OPTIONS] [--] [MEDIA...]
```

## Options

| Flag | Description |
| --- | --- |
| `-h`, `--help` | Print usage information and exit with code `0`. |
| `-v`, `--version` | Print application name and version and exit with code `0`. |
| `--enqueue` | Append specified media targets to the playback queue instead of immediately replacing playback. |
| `--fullscreen` | Launch the desktop window in fullscreen mode. |
| `--paused` | Load the initial media target in a paused state. |
| `--start=<time>` | Seek to `<time>` on startup (`seconds`, `MM:SS`, or `HH:MM:SS`). |
| `--new-instance` | Start an independent process instead of forwarding to an existing instance. |
| `--e2e-smoke` | Run the headless UI smoke check and exit. |
| `--gallery` | Open the developer component gallery. |
| `--` | End-of-options marker; all following arguments are treated as media targets even if prefixed with `-`. |

## Target Validation & Safety

- Relative local paths are resolved against the current working directory.
- Filenames beginning with `-` can be passed safely after `--` (for example, `aurora_desktop -- -clip.mp4`).
- Only `file`, `http`, `https`, `rtsp`, `rtsps`, `mms`, and `rtmp` URI schemes are accepted; dangerous schemes such as `javascript:` or `intent:` are rejected.
- Network URLs are flagged for explicit network-access policy handling and never passed to a system shell.
