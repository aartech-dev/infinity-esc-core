# Validator Requests

This directory contains only generic validator request examples.

## Layout

- `requests/*.json`: validator request manifests
- `attachments/*`: optional payload files referenced by request manifests

## Notes

- `docker-artifact-inspect-smoke.json` is a container-safe generic artifact-inspect smoke request.
- requests may define top-level `sources[]`; when present the validator runtime
  materializes the listed repos automatically and uses the first source as the
  primary contract owner.
- Core keeps only the public demo build-inspect sample here:
  - `requests/b01-public-demo-build-inspect.json`
- Product-, board- and Engine-specific build-inspect or flash flows belong in the consuming repo, not here.
