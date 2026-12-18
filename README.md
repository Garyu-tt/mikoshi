[**English**](README.md) · [Русский](README.ru.md) · [Українська](README.uk.md)

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/brand/mikoshi-banner-dark.svg">
  <img alt="Mikoshi — connectome runtime" src="docs/assets/brand/mikoshi-banner-light.svg" width="100%">
</picture>

[![Stage: experimental](https://img.shields.io/badge/stage-experimental-66519A?style=flat-square)](docs/public/STATUS.md)
[![License: GPL-3.0+](https://img.shields.io/badge/license-GPL--3.0%2B-485E76?style=flat-square)](LICENSE)

**A CPU-first connectome runtime with explicit state, provenance and checkpoints.**

[Documentation](docs/README.md) · [Status](docs/public/STATUS.md) · [Roadmap](docs/public/ROADMAP.md) · [Releases](https://github.com/Garyu-tt/mikoshi/releases)

## Why I am building Mikoshi

I want to study a nervous system through its topology, signals and saved state.
Mikoshi brings executable circuits, 2D views and Engram checkpoints into a
recursive AdamantiumToolKit / Mechanicus IDE module.

I am **Mirbi (Garyu-tt)**, founder and author of the concept and architecture.
I set requirements and verification criteria; LLMs and several independent AI
agents help with code, research, debugging and tests. I invest substantial
personal funds, compute and time. Trust rests on reproducible checks and review;
[authorship remains explicit](docs/public/CREDITS.md).

## What is implemented

| Area | Scope |
| --- | --- |
| Recursive units | Versioned manifests, dependencies, live capability gating, persistent toggles. |
| Neural runtime | Bounded CPU LIF circuits, nervous bus, opt-in adapters for pinned retina sources. |
| Engram | Checkpoint/restore contracts and source/state validation. |
| Interface | Embeddable 2D retinal, brain and spinal views; authenticated local API. |

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/assets/brand/mikoshi-architecture-dark.svg">
  <img alt="Mikoshi runtime and checkpoint boundaries" src="docs/assets/brand/mikoshi-architecture-light.svg" width="100%">
</picture>

## Evidence and limits

**18 December 2026:** main [`53b362da`](docs/public/STATUS.md);
105 local tests passed. The [R13 record](docs/retina_r13.md) reports
920 × 920 per eye, synthetic input, 802,451 matching spikes and identical final
state after continuing from Engram. That experiment requires external,
checksum-pinned retina sources.

Physical sensors/actuators, a complete brain, process isolation and production
host integration remain unqualified. Capability gating is in-process.
[Evidence and open research](docs/public/STATUS.md).

## Local preview

```bash
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements.txt
python -m unittest discover -s tests -q
python tools/verify_size.py
python -m server.api
```

Open `http://127.0.0.1:8768` with the temporary token printed by the server.
Local Bearer authentication is separate from host IAM/SSO.
[Setup and source requirements](docs/public/GETTING_STARTED.md).

## Ecosystem and credits

[Noosphere](https://github.com/Garyu-tt/noosphere-lite-mcp) explores persistent
agent memory. [HQ500M](https://github.com/Garyu-tt/mikoshi-hq500m) and
[HQ8.6B](https://github.com/Garyu-tt/mikoshi-hq8.6b) are separate synthetic
neural-address research, not measured biological connectomes.
The [legacy Children tree](https://github.com/Garyu-tt/mikoshi/tree/archive/legacy-children-2026-11-18)
remains archived.

[Credits and acknowledgements](docs/public/CREDITS.md) ·
[Third-party notices](docs/public/THIRD_PARTY_NOTICES.md) · [AUTHORS](AUTHORS.md).
Original work: GPL-3.0-or-later; earlier grants remain valid.
