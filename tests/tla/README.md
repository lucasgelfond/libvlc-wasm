# TLA+ verification with `tla-ts` (no Java)

Standalone TypeScript protocol models checked directly with [`tla-ts`](https://github.com/aidenybai/tla-ts) (`tla@0.0.22`), which transpiles TS to TLA+ and runs a pure-TypeScript TLC reimplementation on Node.js with zero JVM/Java dependency.

Save and re-run these whenever you modify the corresponding C or JS protocols:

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
| `player-lifecycle.tla.ts` | `packages/core/src/player.js` (`open`), `worker.js` | 63 (45) | 9 | **PASS** — `activeMrlStillMounted`, `latestOpenWins`, `noStaleMountLeak` |
| `webcodecs.tla.ts` | `native/webcodecs.c`, `packages/core/src/engine.js` (`webCodecsHost`) | 1,956 (858) | 20 | **PASS** — `noUseAfterFree`, `queueBounded`, `inflightNonNegative`, `noLeakedInflightOnFullQueue` |

## Issues caught & fixed

1. **`native/webcodecs.c` (`wv_wc_push`) — `sys->inflight` leak on full queue:**
   `wv_wc_push()` previously returned early when `sys->queued == MAX_QUEUED` *before* decrementing `sys->inflight` (and without waking `Decode()`). `tla-ts` found an 11-state counterexample where `inflight` stayed permanently leaked after full-queue drops.
   - **Fixed in `native/webcodecs.c`:** decrement `sys->inflight` when `gen == sys->gen && sys->inflight > 0` before the `MAX_QUEUED` check, and call `vlc_cond_broadcast(&sys->wait)` on early drop. *(Run `./build.sh link` to bake into `packages/core/wasm/libvlc.wasm` and `VARIANT=sout ./build.sh link` for `libvlc-sout.wasm`.)*

2. **`packages/core/src/player.js` (`open`) — stale overlapping `open()` guard:**
   With `bridge.c`'s strict FIFO control queue, overlapping `open()` calls never unmounted an active MRL, but a slow `blob:`/`data:` fetch inside `toMrl()` could let an older `open()` silently overwrite a newer one.
   - **Fixed in `packages/core/src/player.js`:** added `_openGen` generation checks after `await this.vlc._mount(...)` (unmounting the stale MRL immediately) and after `await this._call('open', ...)` (skipping `play()`/`addSubtitles()` on superseded opens).

## Trace files

When a model finds a violation, `tla-ts` writes `Program_TTrace_*.{tla,bin}` next to it. These are ignored via `.gitignore`.
