# ADR-0004: SQLite for Local Persistence

- **Status**: `accepted`
- **Date**: `2026-12-05`

## Context

Aurora Player *(provisional codename)* requires offline-first local storage for user preferences, playlists, recent items, and playback resume positions with ACID durability and zero external database daemon dependencies.

## Decision

Use **SQLite** (encapsulated in `src/persistence/`, running in WAL mode on a serialized persistence worker) as the sole local persistence engine.

## Alternatives Considered

1. **JSON / TOML Flat Files**:
   - *Pros*: Human-readable, zero binary dependency, trivial for small key-value preferences.
   - *Cons*: Fragile under concurrent writes or sudden process termination; poor query performance once recent-history or playlist entries grow into thousands of rows.
2. **Embedded Key-Value Store (LMDB / RocksDB)**:
   - *Pros*: Very high raw read/write throughput.
   - *Cons*: No relational queries/foreign keys/migrations out of the box; heavier build footprint (especially RocksDB) and less portable tooling for inspection/backups.

## Consequences / Tradeoffs

- **Positive**: Public-domain core, battle-tested ACID transactions, single-file database per profile, simple schema migrations, and zero network/daemon overhead.
- **Negative**: Requires explicit schema-migration discipline and ensuring SQLite queries never run on the Qt UI thread.

## Revisit Triggers

- Persistence write/query latency on the dedicated worker exceeds **50 ms at p99** for 50,000+ library/playlist items, or schema migrations cause corruption across release upgrades.
