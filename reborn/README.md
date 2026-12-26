# Mikoshi Reborn — R001

Founder and architecture: Mirbi (Garyu-tt). Experimental native desktop laboratory. Preserve legacy Mikoshi and its license.

## Invariants
Exactly five top-level sections: Home (read-only monitoring), World, Factory, Life, System. EXO UI adaptive three-column shell. No extra global tabs. Native desktop, not a browser shell. Existing runtime remains independent.

## Modules
World: Minecraft 1.20.1 bridge, provisional loader, local versioned IPC, pause/step, dynamic asset import. Factory: universal semantic sparse voxel generation, shared coordinates and material IDs, Mod Studio component authoring. Life: organism generator and Neural Forge, configurable up to 500000 neurons per instance; no prebuilt brain. Engram binds body, neural topology, state and provenance; clone together. System: engines, plugins, compute budgets, storage. Home: telemetry only.

## R001 gate
Five-section contract test; stable navigation IDs; pinned authorized ExoUI desktop dependency; actual native Windows build and presented frame; no fake engine readiness. Keep generation and simulation off UI thread. No external services or GPU requirements for shell. Legacy tests remain intact. No private upstream source copied into public repository.

## Later gates
R002 Minecraft handshake and import; R003 unified multilayer Steve and unrelated object using same generator; R004 component-based mod export; R005 reproducible 500000-neuron topology generation with bounded memory; R006 tissue and vascular growth with flow checks; R007 integrated replay and telemetry.

Status: architecture only; native host, generators and bridges not implemented by this document.
