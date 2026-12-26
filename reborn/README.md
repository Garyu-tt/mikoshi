# Mikoshi Reborn — R001

Founder and architecture: Mirbi (Garyu-tt). Experimental native desktop laboratory. Preserve legacy Mikoshi and its license.

## Invariants
Exactly five top-level sections: Home (read-only monitoring), World, Factory, Life, System. EXO UI adaptive three-column shell. No extra global tabs. Native desktop, not a browser shell. Existing runtime remains independent.

## Modules
World: planned Minecraft 1.20.1 bridge, provisional loader, local versioned IPC, pause/step, dynamic asset import. Factory: planned universal semantic sparse voxel generation, shared coordinates and material IDs, Mod Studio component authoring. Life: organism generator and Neural Forge, with an initial target of roughly 500000 neurons per instance, not a fixed brain. Engram binds body, neural topology, state and provenance; clone together. System: engines, plugins, compute budgets, storage. Home: telemetry only.

## Implemented in R001

- Native Windows shell with an authorized, clean ExoUI checkout pinned by `contracts/exoui.lock.json`. No private upstream source copied into this repository.
- Life → Nervous system: up to 512 named, reorderable region cards; neuron and internal directed synapse counts; topology choices; up to 4096 directed projections; spinal motor/sensory buses to 85 virtual keys/buttons. Click or drag Output → Input; scroll between endpoints; Trace displays one selected projection to limit wire clutter. Invalid numeric edits are flagged and cannot be saved.
- Save/Load Blueprint: version-2 `.mkb` text with canonical numeric records and hex UTF-8 names. Bound 1 MiB input, stable region IDs and ordering, count/type/capacity validation, valid virtual ports, transactional load. Version 2 persists per-region signed world positions and camera center/zoom; v1 loads with a deterministic grid and default camera. Windows Save uses a same-directory staged replacement. Blueprint is not a trained brain or simulator checkpoint.
- Life → Nervous system → Canvas: free card positioning, background pan, cursor-anchored zoom (1–200%), Fit, Prev/Next centered selection, selected-region inspector, and Output → Input wiring at 45% or greater. Trace cycles a single incident projection; offscreen cards are culled. The existing Card list remains the full projection and virtual-device editor. No automatic brain generation.
- Life → Connectome generator: explicitly Estimate or Generate from the current blueprint. Unsigned 64-bit seed, 1–128 MiB UI output budget, default 64 MiB. Generation runs on a cancellable background worker; no automatic generation on navigation. Results are unweighted directed structural edges in RAM. Preview is discarded on clear or leaving unless explicitly transferred to the shell-owned runtime slot with Keep in runtime; Release frees it. The runtime is a structural snapshot, not executing neurons. It survives navigation and subsequent blueprint edits; generation is disabled while the slot is occupied. Export .mkc streams the exact snapshot and source blueprint with a bounded background worker; Windows uses a staged atomic replacement. Portable v1 decoding validates the version, limits, all deterministic ranges/edges and checksum; no UI import yet. See [archive contract](contracts/connectome-archive-v1.md). The generator validates before allocating edge/range arrays; the budget is output array bytes, not total process RSS. No neuron state array is allocated.
- Generator v1 uses deterministic integer traversal and stable region IDs independent of card order. Random sparse traverses an affine pseudo-random permutation (not uniform independent sampling); Ring visits nearest cyclic offsets first; Small world is a small-world-inspired local-first/seeded-longer-offset ordering, not a calibrated biological model; Layered prioritizes forward links between two contiguous layers, then feedback and intra-layer links; Lattice prioritizes orthogonal rectangular-grid neighbors, then remaining pairs as density requires. Projections: Random sparse, normalized cyclic Topographic, distinct endpoint One-to-one. All produce exact counts without duplicate directed pairs or self-loops. Device link metadata remains in blueprint; no mapping to individual neurons yet.

## R001 gate
Five-section contract test; stable navigation IDs; pinned authorized ExoUI desktop dependency; actual native Windows build and presented frame; no fake engine readiness. Keep generation and simulation off UI thread. No external services or GPU requirements for shell. Legacy tests remain intact.

## Later gates
R002 Minecraft handshake and import; R003 unified original multilayer voxel models using the same generator; R004 component-based mod export; R005 large-scale measured topology generation with bounded memory; R006 tissue and vascular growth with flow checks; R007 integrated replay and telemetry.

Status: R001 native shell, blueprint editor and early structural generator implemented. Physical organism, simulation scheduler, world bridge, voxel/mod generation, runtime plasticity and Engram are not implemented.
