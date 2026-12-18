# Local preview and verification

[Documentation](../README.md) · [Architecture contract](../adamantium-integration.md)

## Install

Use an isolated Python environment. The repository CI targets Python 3.11 and
3.13; the documentation audit also ran on 3.12. NumPy's declared range is in
[requirements.txt](../../requirements.txt).

```bash
git clone https://github.com/Garyu-tt/mikoshi.git
cd mikoshi
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements.txt
python -m unittest discover -s tests -q
python tools/verify_size.py
python -m server.api
```

The preview defaults to `127.0.0.1:8768`. When `MIKOSHI_API_TOKEN` is absent,
the server generates a temporary token and prints it locally. Supply that token
to the client. A configured token is also supported through the environment.
Do not commit a real token or use the preview's development Bearer mechanism as
production host IAM/SSO.

This command runs the local API and 2D client, not the complete
AdamantiumToolKit / Mechanicus IDE host. The server requires an explicit token
for a non-loopback bind; public ingress and production authentication need
separate integration.

## What appears in the UI

Capability availability comes from valid manifests **and** registered handlers.
A declared module does not automatically make a working action. The management
catalog validates containment, versions, dependencies and action ownership.
Only in-process gating is implemented. See [R15](../recursive-safety-r15.md).

## Neural source requirements

- CPU circuits require topology files matching
  [connectome.cpu.v1](../../contracts/connectome.cpu.v1.json), supplied through
  `MIKOSHI_CONNECTOME_DIR`. No measured brain or default neural topology is bundled.
- The original retina experiment needs the externally provided files named in
  [retina_source_pins.json](../../heritage/retina_source_pins.json). Set
  `MIKOSHI_RETINA_LEGACY_DIR` only to a directory of verified originals you may
  use. The loader checks identity and hashes before import.
- Retina originals and generic CPU LIF circuits are separate execution paths.
  The [R13 checkpoint result](../retina_r13.md) does not qualify an arbitrary
  circuit, physical camera or motor.

Checkpoint archives preserve explicit specimen state under their own versioned
contracts. Use disposable research inputs for initial verification and keep
private Engrams, recordings and generated state out of Git.
