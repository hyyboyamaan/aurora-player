# ADR-0022: Plugin Isolation Runtime (`Slice 118`)

- **Status**: Accepted
- **Date**: `2026-12-30`

## Options Considered

1. **In-Process Native Shared Libraries (`dlopen` / `LoadLibrary`)**: **REJECTED** — no memory/CPU isolation; a single crash or pointer bug compromises the entire player process and `ICredentialStore`.
2. **Embedded Scripting Language (Lua/QuickJS)**: Low overhead, easy sandboxing of memory & instruction count, but requires maintaining custom bindings.
3. **WASM Sandbox / Isolated Child Process with Length-Prefixed IPC**: Strongest memory/crash isolation with explicit resource budgets (fuel/memory caps, OS process boundary).

## Decision

Adopt a **constrained, capability-brokered sandboxed runtime** (WASM / isolated worker process with length-prefixed versioned IPC) behind `IPluginRuntime`. No native plugin loading path (`dlopen`/`LoadLibrary`) is permitted in `src/`.
