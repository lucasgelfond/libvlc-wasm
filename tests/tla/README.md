# TLA+ verification with `tla-ts` (no Java)

Standalone TypeScript protocol models checked directly with [`tla-ts`](https://github.com/aidenybai/tla-ts) (`tla@0.0.22`), which transpiles TS to TLA+ and runs a pure-TypeScript TLC reimplementation on Node.js with zero JVM/Java dependency.

Run any model:

```sh
npx tla tests/tla/triple-buffer.tla.ts
npx tla tests/tla/audio-ring.tla.ts
npx tla tests/tla/http-cache.tla.ts
npx tla tests/tla/player-lifecycle.tla.ts
npx tla tests/tla/webcodecs.tla.ts
```

## Results

| Model | Source files | States (distinct) | Depth | Result |
| --- | --- | ---: | ---: | --- |
| `triple-buffer.tla.ts` | `native/webframe.c`, `packages/core/src/renderer.js` | 4,652 (2,729) | 29 | **PASS** — `noTornRead`, `noUseAfterFree`, `validBufferIndex`, `drawnWithinSeq` |
| `audio-ring.tla.ts` | `native/webaudio.c`, `packages/core/src/audio-worklet.js` | 7,465 (2,752) | 26 | **PASS** — `readNeverExceedsWrite`, `usedWithinCapacity`, `drainOnlyWhenEmpty` |
| `http-cache.tla.ts` | `packages/core/src/worker.js` (`createLazyFile`) | 69 (17) | 3 | **PASS** — `boundedSize`, `currentChunkCached`, `noDuplicates`, `cacheMapMatchesQueue` |
| `player-lifecycle.tla.ts` | `packages/core/src/player.js` (`open`), `worker.js` | 45 (30) | 9 | **PASS** (with FIFO `bridge.c` control queue) — `activeMrlStillMounted`, `activeMatchesPlayerMrls` |
| `webcodecs.tla.ts` | `native/webcodecs.c`, `packages/core/src/engine.js` (`webCodecsHost`) | 340 (214) | 11 | **FAIL** — `noLeakedInflightOnFullQueue` violated |

## Real issue found

### `native/webcodecs.c` (`wv_wc_push`) — `sys->inflight` leak on full queue

In `native/webcodecs.c`, `wv_wc_push()` checks `sys->queued == MAX_QUEUED` and returns early (freeing `data`) **before** decrementing `sys->inflight`:

```c
if (gen != sys->gen || sys->queued == MAX_QUEUED ||
    format < 0 || format >= WV_LAYOUT_COUNT) {
    vlc_mutex_unlock(&sys->lock);
    free(data);
    return;
}
...
if (sys->inflight > 0)
    sys->inflight--;
```

`tla-ts` produced an 11-state counterexample where 3 packets are submitted (`inflight = 3`), the first 2 fill the queue (`queued = 2 == MAX_QUEUED`, `inflight = 1`), and the 3rd is dropped on full queue — leaving `pendingGens = []` while `inflight` stays stuck at `1`. Repeated drops can leave `sys->inflight > MAX_INFLIGHT` permanently until the next `Flush()` or drain, causing `Decode()` to hit the 500 ms backpressure timeout on every frame.

**Fix (next wasm rebuild):** decrement `sys->inflight` when `gen == sys->gen && sys->inflight > 0` *before* the `sys->queued == MAX_QUEUED` early return (still skip decrementing for stale `gen != sys->gen` since `Flush()` already reset `inflight = 0`).

## Additional note on `player.js`

With `bridge.c`'s strict FIFO control thread, overlapping `player.open(A)` and `player.open(B)` never unmount the active MRL (all 45 states pass). However, if `open(A)` spends time fetching a `blob:`/`data:` URL inside `toMrl()` while `open(B)` finishes mounting first, `open(A)` will silently replace `B` once its fetch resolves (a UX race that an `_openGen` check would prevent).

## Cleanup note

When a model finds a violation, `tla-ts` writes a `Program_TTrace_*.tla` file in the same directory; remove those trace files before committing if you run checks manually.
