// Model of the bounded LRU HTTP range-cache in packages/core/src/worker.js:
//   createLazyFile(): recent array + delete lazy.chunks[recent.shift()]
//
// Parameters kept small (cap=2, 4 chunks) for exhaustive state-space check.

const CAP = 2;
const CHUNKS = [0, 1, 2, 3];

// recent tracks cached chunk ids in LRU order (oldest at index 0, newest at end)
let recent: number[] = [];
let cached: Record<number, boolean> = { 0: false, 1: false, 2: false, 3: false };
let last = -1;
let lastRead = -1;

function access(chunk: number) {
  lastRead = chunk;
  if (chunk !== last) {
    last = chunk;
    const at = recent.indexOf(chunk);
    if (at !== -1) recent.splice(at, 1);
    recent.push(chunk);
    if (recent.length > CAP) {
      const evicted = recent.shift()!;
      cached[evicted] = false;
    }
  }
  cached[chunk] = true;
}

export const read0 = () => access(0);
export const read1 = () => access(1);
export const read2 = () => access(2);
export const read3 = () => access(3);

// --- Invariants ---

// Cache never exceeds configured bound
export const boundedSize = () => recent.length <= CAP;

// The chunk just accessed is always present in the cache
export const currentChunkCached = () => lastRead === -1 || cached[lastRead] === true;

// No duplicate entries in LRU queue
export const noDuplicates = () => {
  for (let i = 0; i < recent.length; i++) {
    for (let j = i + 1; j < recent.length; j++) {
      if (recent[i] === recent[j]) return false;
    }
  }
  return true;
};

// Cached flag map stays in exact sync with recent[]
export const cacheMapMatchesQueue = () => {
  return CHUNKS.every((c) => cached[c] === recent.includes(c));
};
