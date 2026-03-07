# Request Volume

Put build request JSON files under:

```text
requests/*.json
```

Optional attachments can live anywhere under this mounted tree. Request files can then
refer to them with relative paths.

Example:

```text
requests/b2.json
attachments/engine/config/motor/profile/custom.json
attachments/engine/config/motor/angle/custom.json
```
