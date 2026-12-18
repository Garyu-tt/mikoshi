# Roadmap

These are engineering directions with acceptance gates, not release dates.
The [status ledger](STATUS.md) records what has already been demonstrated.

| Direction | Next useful result | Acceptance evidence |
| --- | --- | --- |
| Host integration | Load the recursive module through Adamantium / Mechanicus contracts with real identity and user-managed views | Reproducible host install, authorized action routing and end-to-end UI checks on supported systems. |
| Isolation | Separate component failure from the host process | Explicit process lifecycle, crash containment, capability revocation and recovery tests. Current gating alone does not meet this goal. |
| Neural sources | Reproducibly load licensed, pinned originals and externally supplied circuit topology | Source ownership/terms, schema and digest checks, and repeatable runs with exact environment and stimuli recorded. |
| Engram continuity | Extend checkpoint coverage while retaining specimen identity and clock semantics | Differential uninterrupted/resumed runs, corrupt input rejection and documented migration boundaries. |
| Physical input and output | Connect sensors and actuators through declared contracts | Recorded real-device input, timing/clock checks, calibration and bounded output tests. Simulation alone does not qualify hardware. |
| 2D inspection | Make state and topology easier to inspect at useful scales | Data-derived levels of detail, faithful state display and bounded rendering cost. |
| CYCLON research | Evaluate the separate two-agent prototype and its curriculum | Reviewed draft, repeatable baselines and resource accounting before larger model or adapter work. |

## Relationship to the ecosystem

Mikoshi explores explicit neural state and research instrumentation.
[Noosphere](https://github.com/Garyu-tt/noosphere-lite-mcp) explores persistent
agent knowledge, source provenance and retrieval. A useful future bridge would
preserve the distinction between neural state, experiment records and a
source-backed memory assertion. A common author or diagram does not establish a
deployed bridge between them.

[HQ500M](https://github.com/Garyu-tt/mikoshi-hq500m) and
[HQ8.6B](https://github.com/Garyu-tt/mikoshi-hq8.6b) investigate synthetic virtual
neural-address representations. They provide separate research context, not a
promise that Mikoshi simulates those populations concurrently.

## Contributing

Start from an explicit contract, a current issue or an open PR. Keep proposed
experiments separate from accepted runtime behavior. Record the input, source
revision, test environment, expected result and actual result. Preserve upstream
authorship and dataset terms. Small reproducible failures are useful evidence;
an attractive visualization by itself is not a neural validation result.
