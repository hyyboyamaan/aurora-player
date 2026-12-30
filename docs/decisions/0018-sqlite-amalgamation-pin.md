# ADR-0018: Pinned SQLite 3.55.0 Amalgamation with FTS5

- **Status**: `accepted`
- **Date**: `2026-12-30`

## Context

Aurora Player requires identical SQLite behavior, migration semantics, and FTS5 full-text search across Windows (MSYS2 UCRT64 ships `3.53.4`), Ubuntu 24.04 CI (`3.45.1`), macOS, and Android. Relying on system SQLite packages introduces version drift and inconsistent `SQLITE_ENABLE_FTS5` compile flags.

## Decision

Pin the official **SQLite `3.55.0` amalgamation** (`sqlite-amalgamation-3550000.zip`, SHA-256 `c3408626159420e3096ff78825648787eb92e3e1250ecbae1ea096cfeb1fd782`) via CMake `FetchContent_Declare` and compile it as static target `aurora_sqlite3` with `-DSQLITE_ENABLE_FTS5 -DSQLITE_THREADSAFE=1`.

### Pragma Policy

- `PRAGMA foreign_keys = ON`: enforces relational integrity on every connection.
- `PRAGMA journal_mode = WAL` (file-backed RW): allows concurrent non-blocking reads alongside a single writer.
- `PRAGMA synchronous = NORMAL`: standard WAL durability trade-off (no data loss on application crash; avoids redundant fsync per commit).
- `PRAGMA busy_timeout = 5000`: tolerates brief lock contention between writer and reader connections.
- `PRAGMA temp_store = MEMORY`: keeps transient sort/query scratch in memory.
