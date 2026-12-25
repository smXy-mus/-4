# Catalog format and pluggable site sources

The portable `Catalog` model accepts a complete list of `Game` records. Replacement is atomic: invalid records or duplicate IDs leave the old list intact. Search currently matches title using ASCII case folding; kind is `ps4` or `homebrew`.

## Version 1 JSON endpoint

A site adapter serves one HTTPS JSON document:

```json
{
  "schema_version": 1,
  "games": [
    {
      "id": "sample-homebrew",
      "title": "Sample Homebrew",
      "description": "A project-owned test entry",
      "cover_url": "https://catalog.example.org/covers/sample.jpg",
      "download_url": "https://downloads.example.org/sample.pkg",
      "kind": "homebrew"
    }
  ]
}
```

Required fields per game: `id`, `title`, `download_url`, and `kind`. Optional fields: `description` and `cover_url`. Download URL accepts validated HTTP(S) or magnet syntax. Cover URL must be HTTP(S). Unknown or duplicate keys are rejected.

Parser limits: 1 MiB per document, 500 games, 16 object fields, 16 nesting levels and 6,000 parsed JSON values. Version must be integer `1`. Strings support standard JSON escapes and UTF-16 surrogate pairs encoded as UTF-8.

## Site source registry

`catalog_source.hpp` provides a small registry for site endpoints:

- `CatalogSource`: stable source ID, display name, HTTPS endpoint, format version, trust state, enabled flag.
- `valid_catalog_source(source)`: rejects invalid IDs, oversized labels, unsupported schemes and invalid enum values.
- `CatalogSourceRegistry`: atomically replaces a source list, adds/removes entries, rejects duplicate IDs/endpoints and caps the list at 32 sources.

Sources start as `unverified`. A `pinned` state is only a declaration that the user has pinned a publisher identity; cryptographic signature verification is not implemented yet. Do not mark a site verified based on HTTPS or peer count alone.

Example source configuration:

```cpp
hub::CatalogSource source{
    "my-site",
    "My catalog",
    "https://my-site.example/api/catalog-v1.json"
};
hub::CatalogSourceRegistry sources;
sources.add(source);
```

The example host is a placeholder. The registry is deliberately separate from networking. The future platform transport will fetch the configured endpoint, enforce redirect/timeout/body-size limits, then pass the response to `parse_catalog_json`. The current milestone does not perform live HTTP requests or scrape any site.

## Security and current limitations

The URL check is preliminary, not a security boundary: network adapters must validate schemes, redirects, host policy and size limits before fetching. Never use a remote title or ID as a filesystem path. A catalog entry does not imply package compatibility or installation support.

The parser does not fetch remote sources, cache cover art, or implement Unicode-aware search. The SDL prototype still parses a bundled placeholder JSON catalog at startup. Live source refresh, cryptographic publisher verification, sorting, filters and cover caching remain separate tasks. Only list content the source owner is authorized to distribute.
