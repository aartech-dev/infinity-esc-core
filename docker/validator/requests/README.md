# Validator Requests

This directory contains example request files and optional attachments for the generic Docker validator.

## Layout

- `requests/*.json`: validator request manifests
- `attachments/*`: optional payload files referenced by request manifests

## Notes

- `docker-artifact-inspect-smoke.json` is a container-safe smoke request that inspects an attached sample artifact.
- `docker-build-inspect-smoke.json` demonstrates build-and-inspect by delegating the build stage to the repo builder adapter.