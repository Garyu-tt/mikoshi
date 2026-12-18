# Current status

Snapshot: **18 December 2026**. Audited default branch:
[53b362da8fd10293f9ff5c9e616af05a6ac54b68](https://github.com/Garyu-tt/mikoshi/commit/53b362da8fd10293f9ff5c9e616af05a6ac54b68).

Mikoshi is an experimental connectome runtime and recursive host module.
Source availability, isolated experiments and deployed integration are separate
claims. This table records the evidence for each.

| Area | Evidence | Boundary |
| --- | --- | --- |
| Recursive units | [R15 safety](../recursive-safety-r15.md): manifest validation, protected management ancestry, persistent toggles, action ownership | In-process capability gating only. Manifest reload does not hot-load Python or isolate crashes. |
| CPU circuits | [R06 contract](../connectome_r06.md), [engine](../../server/connectome_engine.py) | Explicitly supplied topology; bounded LIF model, manually requested ticks. The documented limits are 2,500 neurons and 20,000 synapses. |
| Checkpoints | [Engram preflight](../r11_engram_preflight.md), [contracts](../../contracts) | Identity and state checks apply to the particular specimen contract, not an entire body or complete brain. |
| Retina R13 | [Report](../retina_r13.md), [validation record](../../heritage/r13_validation.json) | Historical isolated run with external pinned originals and synthetic input; not a new hardware run during this documentation audit. |
| UI and host | [2D projections](../visual2d_r05.md), [integration contract](../adamantium-integration.md) | Local preview and host-embeddable client. Production IAM, Windows end-to-end installation and real sensors/actuators are not qualified. |

## Recorded retina result

R13 reports 920 × 920 photoreceptors per eye. A checkpoint after seven phases
followed by thirteen continued phases matched **802,451 spikes** and final neural
state. The compressed Engram occupied 4,526,726 bytes. Over a separate five-phase
epoch, native sparse input matched 106,211 spikes; the last packet was 1,015,782
bytes against 5,078,400 raw RGB bytes. These figures describe that experiment
and geometry, not a general performance guarantee.

The historical validation did not directly execute the final R13 CLI command;
it used the R12 smoke path with full-resolution geometry. Current R16 source
adds CLI portability work. Neither fact establishes Windows end-to-end acceptance.

## Validation observed in this audit

- Default-head [GitHub source-validation run](https://github.com/Garyu-tt/mikoshi/actions/runs/44945749753): success.
- Local Linux, Python 3.12.16 and NumPy 2.3.5:
  `python3 -m unittest discover -s tests -q` — **105 tests, OK**.
- `python3 tools/verify_size.py` — passed with the new editable documentation and vector sources.

The existing source-size gate limits editable files to 5,000 bytes. It is
preserved. Tests above qualify the checked source and environment, not physical
hardware or remote deployment.

## Open work, not merged capability

| PR | Scope | Status at audit |
| --- | --- | --- |
| [#3 CYCLON Twins R0](https://github.com/Garyu-tt/mikoshi/pull/3) | Small NumPy recurrent prototype, two states, peer exchange, bounded loop and GitHub metadata curriculum | Draft; optional unit disabled. No 80B weights trained or loaded. |
| [#6 Gemini worker](https://github.com/Garyu-tt/mikoshi/pull/6) | Proposed bounded automation publishing separate draft PRs | Draft; head validation failed. Does not establish an active production worker. |

The former Children v0.1.0 tree remains in its [archive branch](https://github.com/Garyu-tt/mikoshi/tree/archive/legacy-children-2026-11-18).
Current source replaced that tree; no live instance or state was migrated by
that source replacement.

[Roadmap](ROADMAP.md) · [Local setup](GETTING_STARTED.md)
