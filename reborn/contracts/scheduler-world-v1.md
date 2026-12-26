# R001 logical scheduler and local World Bridge v1

## Scope

The shell owns one scheduler independently of the active tab, retained
connectome, blueprint and generators. World → Simulation exposes Run, Pause,
Step, Replay, Exit replay and Reset trace. Home remains monitoring-only.
The clock is initially paused, and has no neural, organism, motor or physics
engine attached. It does not launch a game, send input, or allocate neurons.

Logical tick numbers start at 1. A pulse advances at most one tick. The Win32
host requests a 50 ms timer while running or waiting for a manual step; paints
are not pulses, elapsed wall time is not replayed and missed timer messages
are not caught up. This is a target rate (20 Hz), not a real-time guarantee.
Step commits one tick then pauses; when waiting for a world reply it remains
pending until a matching reply arrives or the user pauses. Pause prevents
logical advancement, including when an already-requested reply arrives.
No automatic failover to synthetic observations is permitted.

History stores up to 4,096 fixed-size records (compile-time cap 256 KiB),
each with the logical tick, optional world observation and cumulative 64-bit
FNV-1a trace. Full history stops before overwrite. Reset intentionally
discards history and detaches the bridge; it does not release the structural
connectome or change a blueprint. Replay starts at tick zero, uses a separate
cursor/digest and the same canonical integer-only trace kernel; it checks
each recorded result, stops on mismatch or end, and never modifies the live
head. No new world requests or observations are accepted in replay.
Replay entry requires a paused clock with no outstanding world request.
Live mode may be resumed from the live head, not the replay cursor.

The trace is a reproducibility check, not cryptographic authentication,
a simulation of neuron dynamics, or a checkpoint of a running game.
R001 history is RAM-only. Persistent replay, actual engine state and phases,
motor execution, wall-clock scheduling accuracy and native timer tests are
future work.

## World Bridge wire ABI

An independently authorized local adapter for an existing Minecraft 1.20.1
client may use this transport-neutral byte interface. The R001 code provides
the codec and session/request state machine. The opt-in [local mailbox transport](world-mailbox-v1.md) uses this ABI; it is not a socket, named pipe, game mod, automatic discovery, remote service or client installation. No game connection exists without an explicitly authorized game-specific adapter. The numeric session ID correlates records; it
is not authentication. All entry points are called on the scheduler owner
thread; a transport must marshal complete frames to that thread.

Exactly 48 bytes per frame, no padding or native struct layout. All integers
little-endian; coordinates are signed two's-complement integer milliblocks.
The target version is a compatibility discriminator, not a claim that an
arbitrary client supports this protocol.

| Offset | Width | Field |
|---:|---:|---|
| 0 | 4 | ASCII `MKWB` |
| 4 | 2 | protocol version = 1 |
| 6 | 1 | kind: 1 Hello, 2 Welcome, 3 Request, 4 Observation |
| 7 | 1 | reserved = 0 |
| 8 | 2 | client major = 1 |
| 10 | 2 | client minor = 20 |
| 12 | 2 | client patch = 1 |
| 14 | 2 | reserved = 0 |
| 16 | 8 | nonzero session ID |
| 24 | 8 | logical tick (zero only for Hello/Welcome) |
| 32 | 4 | x |
| 36 | 4 | y |
| 40 | 4 | z |
| 44 | 4 | flags (bit 0 grounded, bit 1 alive; all other bits zero) |

Hello, Welcome and Request must have zero coordinate and flag fields.
Observation carries the adapter's current position and flags only; there
are no world assets or game-control commands. Out-of-range milliblock
coordinates must be rejected by the adapter rather than silently wrapped.
Unknown versions, kinds, reserved fields, invalid flags, size mismatches,
zero IDs/ticks and invalid payloads are rejected without advancing the clock.

1. An authorized host calls `authorizeWorld(nonzeroFreshSession)` while
   paused and not replaying. It must never reuse a session after disconnect.
2. The adapter sends Hello with that session; `worldHello` validates it and
   returns the one Welcome frame. The host must deliver the returned frame
   or detach on transport failure.
3. A Run/Step pulse creates at most one Request for the next tick.
   `takeWorldRequest` hands it off exactly once while running or stepping.
   A transport must deliver it or pause and detach on failure.
4. The client replies with one Observation for the identical session/tick.
   `receiveWorld` rejects early, duplicate, stale, future and wrong-session
   replies. Accepted data remains staged until the scheduler commits the
   tick. No advancement occurs while paused or before a matching reply.
5. `detachWorld` pauses and clears the pending request/sample. It does
   not implicitly resume offline execution. The owner must explicitly run
   or step again. A missing reply waits indefinitely without consuming more
   history or creating further requests; transport timeout policy belongs to
   the eventual adapter.

The portable loopback test exchanges exact byte frames with a synthetic client. The mailbox contract additionally documents separate-process fixtures. Neither is a test against Minecraft or the native Win32 transport.
