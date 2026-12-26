# R001 World Bridge local mailbox transport v1

The existing [48-byte World Bridge protocol](scheduler-world-v1.md) now has
an opt-in local filesystem transport. No network listener, discovery,
remote execution, game start, motor commands or Minecraft assets.

## Owner opt-in (Windows native host)

The owner must supply an existing **private local fixed-drive directory** and
a fresh nonzero unsigned 64-bit session ID. Example (paths illustrative):

```text
mikoshi_reborn.exe --world-mailbox "C:\path\to\private-project-dir" 12345
```

The host creates exactly one new child `mk-world-12345`, refuses an existing
session directory, authorizes the scheduler while paused, and opens World →
Minecraft bridge. The user gives that exact session directory and ID to a
separately authorized client-side integration. No session is started by the
normal application launch. Use only a trusted private parent: the ID is a
correlation value, **not credentials**, and this is not a security boundary
against another process with write access to that directory. The native
host rejects non-fixed drives; the portable component assumes a trusted
local filesystem. No ACLs, keys, firewalls or network settings are changed.

World → Simulation Run/Step drives logical requests; the bridge polls on the
existing 50 ms host timer even while paused, permitting Hello and staged
replies. A paused scheduler cannot commit a tick. Replay performs no mailbox
I/O. Detach local session pauses and clears the in-memory bridge; Reset trace
also closes it. A malformed frame or I/O error detaches and pauses rather
than silently switching to clock-only execution. A missing response stalls
until the owner pauses/detaches. The session files are retained on close or
fault, without automatic recursive removal. Stop the client poller separately
when detaching; a fresh session ID is mandatory for reconnection.

## File exchange

Two fixed slots, `client.frame` (client → host) and `host.frame` (host →
client), contain exactly one little-endian 48-byte ABI frame each. Each
direction has one writer and one reader. A sender creates an exclusive
`<slot>.stage` directory and writes/closes `frame` inside it. Atomic
publication uses a same-filesystem hard link to the final name (no
replacement). The staging file and directory are removed afterward.
This requires a local filesystem supporting hard links, e.g. NTFS or a
compatible Linux filesystem. Fail rather than fall back to an unsafe
non-atomic overwrite. The other side reads at most 49 bytes, validates
length and then removes only the consumed slot. No unbounded queues or
file scans; there is one outstanding request. The owner must not edit/copy
session slots while connected. A crash can leave staging files; never
recover by reusing an old directory.

Transport contract: Hello/Welcome followed by Request/Observation; no
implicit messages, all scheduler-side v1 checks remain in force. No
confidentiality, adversarial filesystem protection, crash durability or
real-time timing guarantee is claimed. Host polling is currently a bounded
local-disk pass on the existing Win32 owner thread; slow disk I/O can delay
rendering and will need an asynchronous transport for hard latency targets.

## Client integration

`reborn/adapters/WorldMailboxClient.java` is a dependency-free Java source
component targeted at Java 17 language/API features, not a compiled
Minecraft mod. It accepts an explicitly provided session directory/ID,
validates Welcome and monotonic Request ticks, emits read-only position
milliblocks and grounded/alive flags. A game-specific authorized adapter
must capture immutable observations on the actual game thread, pass them
to the component's `ObservationSource` on an I/O thread, call `begin()`
once and poll until stopped. A null snapshot means wait (no fake player).
`Observation.fromBlocks` checks range/finite values; it does not silently
wrap coordinates. Call `close()` when stopping the adapter.

Portable tests exercise actual separate C++ host/Python peer and C++ host/
Java peer processes using the filesystem. The Java source launcher fixture
is synthetic, not Minecraft, and only runs with explicit `--fixture`.
The Java component was executed under OpenJDK 21; Java 17 runtime and native
Windows transport have not been tested. A loader-specific integration and
game-thread validation remain separate work.
