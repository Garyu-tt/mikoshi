# Connectome archive (.mkc), version 1

A portable structural graph snapshot, not a neural state, trained model or simulation checkpoint. Generated only by an explicit user action. Integers are unsigned little-endian; no native C++ layout, float, pointer or padding is serialized.

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 8 | ASCII magic `MKCNCTM1` |
| 8 | 4 | archive version = 1 |
| 12 | 4 | generator algorithm version = 1 |
| 16 | 8 | original generator seed |
| 24 | 4 | canonical blueprint byte count B (1..1 MiB) |
| 28 | 4 | region count R (1..512) |
| 32 | 8 | total neurons |
| 40 | 8 | total directed edges E |
| 48 | B | exact UTF-8 canonical .mkb v2 snapshot, including layout and virtual-device metadata |
| 48+B | 20*R | ranges: region ID u32, first global index u64, count u64; sorted by region ID |
| 48+B+20*R | 16*E | edges in deterministic generator order: source index u64, destination index u64 |
| 48+B+20*R+16*E | 8 | FNV-1a-64 of every preceding byte (offset basis 14695981039346656037, prime 1099511628211) |

No trailing bytes. FNV is an accidental-corruption checksum, not authentication. Decoder requires the embedded blueprint to re-encode byte-identically and compares every record with the deterministic v1 generator at the stored seed; arbitrary foreign edge sets are not supported. It validates counts and checks the caller's graph-array budget (hard cap 128 MiB) before edge allocation. It allocates only one generated graph and no per-neuron state or duplicate-edge index. Encoded file bytes differ from in-memory array bytes due to ranges, blueprint and headers.

Export holds a shared read-only structural snapshot captured at generation, not the live editor. One shell-owned runtime slot may take the preview without copying arrays; it persists on navigation, explicit release frees it after any outstanding export lease completes. Generation is disabled while occupied. The Windows export is user-triggered, same-directory staged, flushed and replaced after successful completion; cancel/failed write before commit leaves the previous file intact. Portable decode is available to future runtime consumers; no UI import, simulation clock or device mapping exists yet.
