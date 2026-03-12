# Request Volume

Generic builder request convention.

Put request JSON files under:

```text
requests/*.json
```

Optional attachments can live anywhere under the mounted request tree and request
files may refer to them with relative paths.

The runtime now supports top-level `sources[]` for request-driven workspace
materialization:

- `type=local` with `path`
- `type=git` with `url` and optional `branch`, `tag` or `commit`
- `mount_as` defines where the repo lands under `${WORKSPACE_ROOT}`
- the first source is the primary repo and owns the builder contract

Core keeps only Core-only public request packs here:

- `requests/b01-public-demo-firmware.json`
- `requests/remora_public_v12_B1.json`

Product-, board- and Engine-specific request packs still belong in the
consuming repo.
