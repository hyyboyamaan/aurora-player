# Constrained Plugin Host Architecture (Slice 120)

## 1. Purpose

`PluginHost` supervises untrusted plugin execution behind `IPluginRuntime` (ADR-0022) so that buggy or hostile plugins cannot crash Aurora Player, block the UI/audio threads, or exhaust host resources.

## 2. Resource Limits & Quotas

| Resource | Default Cap | Enforcement |
|---|---|---|
| Memory | `16 MiB` (`16 * 1024 * 1024` bytes) | Checked pre/post invoke; exceedance faults the plugin immediately |
| Instruction / Step Budget | `100,000` steps per dispatch | Runtime halts execution on step limit and host transitions plugin to `Faulted` |
| Wall-Clock Execution Budget | `50 ms` per dispatch | Exceedance faults the plugin and prevents UI/event-loop starvation |
| Message Rate | `60` messages/second | Excess dispatches are rejected with rate-limit error |
| Output Payload Size | `64 KiB` (`65,536` bytes) | Oversized responses are truncated/rejected and fault the plugin |

## 3. Supervisor & Restart Policy

- Normal lifecycle: `Unloaded` -> `Running` -> `Stopped`.
- On any limit breach or runtime fault, `PluginHost` transitions to `Faulted` and records a redacted fault reason.
- Automatic restarts use exponential backoff (`100 ms * 2^attempt`) and stop permanently after `maxRestarts` (`3`) faults so a broken plugin never enters a silent crash-restart loop.
- No `dlopen`, `LoadLibrary`, or arbitrary native shared-library loading is permitted.
