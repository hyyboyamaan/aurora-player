# Soak & Long-Running Reliability Testing (Slice 141)

## 1. Seeded Soak Runner

- **Test Target:** `reliability.soak_smoke` (`tests/reliability/test_soak_runner.cpp`)
- **CLI Runner:** `tools/scripts/soak.sh --hours <N> --seed <seed>`
- **Weekly Sanitizer Soak:** Scheduled via `.github/workflows/nightly-sanitizers.yml`

## 2. Failure Triage & Reproduction

1. Record the printed `seed` from the failing soak log.
2. Reproduce deterministically in one command:
   ```bash
   bash tools/scripts/soak.sh --hours 1 --seed <failing-seed>
   ```
3. Check `MemoryBudgetManager` / `BoundedLruByteCache` invariants and attach minimized action sequence as a regression test.
