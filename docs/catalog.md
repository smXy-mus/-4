# Catalog format and model

The portable `Catalog` model accepts a complete list of `Game` records. Replacement is atomic: invalid records or duplicate IDs leave the old list intact. Search currently matches title using ASCII case folding; kind is `ps4` or `homebrew`.

## Version 1 JSON

The core parser is `parse_catalog_json(json, catalog)`. It parses and validates a complete document before replacing the destination catalog. On any failure, the previous catalog remains unchanged.

```json
{
  "schema_version": 1,
  "games": [
    {
      "id": "sample-homebrew",
      "title": "Sample Homebrew",
      "description": "A project-owned test entry",
      "cover_url": "",
      "download_url": "https://downloads.example.org/sample.pkg",
      "kind": "homebrew"
    }
  ]
}
```

Required fields per game: `id`, `title`, `download_url`, and `kind`. Optional fields: `description` and `cover_url`. Unknown or duplicate keys are rejected. `kind` must be `ps4` or `homebrew`; download URLs must pass the core HTTP(S)/magnet syntax check; cover URLs must be HTTP(S).

Parser limits: 1 MiB per document, 500 games, 16 object fields, 16 nesting levels and 6,000 parsed JSON values. Version must be the integer `1`. Strings support standard JSON escapes and UTF-16 surrogate pairs encoded as UTF-8. Floating-point numbers are not accepted in this schema.

## Security and current limitations

The URL check is preliminary, not a security boundary: network adapters must validate schemes, redirects, host policy and size limits before fetching. Never use a remote title or ID as a filesystem path. A catalog entry does not imply package compatibility or installation support.

The parser does not fetch remote sources, cache cover art, or implement Unicode-aware search. The SDL prototype parses a bundled placeholder JSON catalog at startup; external file/remote source loading is not wired yet. Only use authorized sources and project-owned test payloads.
