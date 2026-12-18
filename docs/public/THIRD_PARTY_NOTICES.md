# Third-party notices

[Credits](CREDITS.md) · [Original author notices](../../AUTHORS.md)

## Repository license

Original project contributions are **GPL-3.0-or-later**. Preserve the complete
[LICENSE](../../LICENSE), existing source headers and author notices.
Previously published revisions under MIT, MPL or other licenses retain the
permissions granted for those revisions; the current GPL does not revoke them.
See [AUTHORS.md](../../AUTHORS.md).

## Runtime dependencies

| Component | Origin and role | Terms |
| --- | --- | --- |
| NumPy | [NumPy Developers](https://github.com/numpy/numpy); CPU arrays and numerical operations, declared in [requirements.txt](../../requirements.txt) | BSD-3-Clause; [v2.3.5 notice](https://github.com/numpy/numpy/blob/v2.3.5/LICENSE.txt), copyright 2005–2025 NumPy Developers. Binary distributions can include additional notices. |
| Python | Python Software Foundation and contributors; interpreter and standard library | [Python license and incorporated software](https://docs.python.org/3/license.html). Preserve the notices of the interpreter being distributed. |
| GitHub Actions | [actions/checkout](https://github.com/actions/checkout), [actions/setup-python](https://github.com/actions/setup-python); source validation workflow | Their upstream licenses and dependency notices apply to those tools. |

These packages are dependencies, not original Mikoshi work. Their complete
distribution notices remain applicable even when installed outside this tree.

## Historical neural sources

The retina loader accepts explicit external originals only after validating
[source pins](../../heritage/retina_source_pins.json). A digest establishes byte
identity, not authorship or permission to redistribute. Those historical source
files are not included here. Do not treat the repository GPL as a grant for
unprovided files or for an external neural dataset.

The [R13 report](../retina_r13.md) describes a synthetic-input experiment with
those pinned sources. It does not import an external biological connectome or
grant rights over one. User-supplied topology, images and Engram state retain
their own provenance and permissions.

## Related research and visual sources

HQ500M and HQ8.6B are linked projects, not vendored dependencies. Their source
and asset notices apply independently. In particular, HQ500M credits its
original brain point-cloud source in its own README; this repository does not
copy that point cloud.

The project diagrams and identity sources live in [docs/assets/brand](../assets/brand).
They document architecture and experiment boundaries; they are not medical
images or evidence of live neural hardware.

## Adding or redistributing material

Keep the upstream author, version, license and required notice with any future
import. This index supplements existing notices; it neither replaces complete
license texts nor assigns all dependencies a single license.
