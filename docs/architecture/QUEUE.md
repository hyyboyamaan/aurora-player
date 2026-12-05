# Playback Queue Semantics — Aurora Player *(Provisional Codename)*

## 1. Boundary Behavior (`next()` / `previous()`)

| RepeatMode | Queue Empty | `next()` at End | `previous()` at Start |
|---|---|---|---|
| `Off` | Returns `nullopt` | Stops (`currentIndex = nullopt`, returns `nullopt`) | Stops (`currentIndex = nullopt`, returns `nullopt`) |
| `One` | Returns `nullopt` | Stays on `currentIndex` | Stays on `currentIndex` |
| `All` | Returns `nullopt` | Wraps to first item (`0`) | Wraps to last item (`size - 1`) |

- **Shuffle**: Builds a deterministic permutation view (`shuffleOrder_`) using an injectable `std::uint64_t` seed (`std::mt19937_64`). All items prior to `shuffleCursor_` form the played history, so `previous()` walks backward through the exact played sequence.

## 2. Remove-Current Behavior (`removeAt(index)`)

| Case | Resulting `currentIndex` |
|---|---|
| Queue becomes empty | `std::nullopt` (stop) |
| Removed `index < currentIndex` | `currentIndex - 1` (tracks same playing entry) |
| Removed `index > currentIndex` | Unchanged |
| Removed `index == currentIndex`, not last item | Stays at `index` (advances to next item) |
| Removed `index == currentIndex`, was last item (`RepeatMode::All`) | Wraps to `0` |
| Removed `index == currentIndex`, was last item (`Off` / `One`) | `std::nullopt` (stop) |
