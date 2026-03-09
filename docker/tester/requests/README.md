# Tester Request Samples

Generic tester request convention.

Directory layout:

- `requests/*.json`: tester request manifests

The tester container reads request files through:

- `REQUEST_FILE`
- or `REQUEST_DIR` + `REQUEST_GLOB`

Requests may define top-level `sources[]`; when present the tester runtime
materializes the listed repos automatically and uses the first source as the
primary contract owner.

Core keeps only the public demo tester request here:

- `requests/b01-public-demo-host-tests.json`

Product-, board- and Engine-specific tester request packs belong in the
consuming repo.
