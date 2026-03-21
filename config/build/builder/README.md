# Core Builder Requests
[placeholder-version: config/build/builder/README.md v2]

Core builder requests are request-manifest examples for Core-owned lanes.

Rules:
- Request JSON lives under `requests/*.json`.
- Top-level `sources[]` may materialize extra repos, but Core remains the contract owner only for Core-owned lanes.
- Product- and private-lane request packs belong outside Core.

Current intent:
- keep one public demo lane for Core HAL regression
- keep builder contract examples current with generic builder adapter behavior
