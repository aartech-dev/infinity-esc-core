# Core Build Request Packs

This tree owns the public `B1` request packs consumed by the generic Docker
builder, tester and validator runtimes from this repo.

Subtrees:

- `builder/`: firmware build requests and builder-side params
- `tester/`: host regression requests
- `validator/`: build-inspect and artifact-inspect requests

`B2` upward lives in `infinity-esc-engine/config/build/...`, so Core keeps only
the public sample lane here and leaves Docker runtime logic under `docker/...`.
