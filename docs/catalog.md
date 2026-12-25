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

## Site source registry and refresh adapter

`catalog_source.hpp` provides:

- `CatalogSource`: stable source ID, display name, HTTPS endpoint, format version, trust state, enabled flag.
- `CatalogSourceRegistry`: add/remove/replace operations, 32-source cap, duplicate ID/endpoint rejection, atomic replacement.
- `CatalogFetch`: injected HTTPS GET callback supplied by the platform networking layer.
- `refresh_catalog_from_source(...)`: fetches one source, rejects disabled/invalid/unsupported sources, caps the response at 1 MiB, parses schema v1, and only then atomically replaces the visible catalog.
- `CatalogRefreshError`: distinguishes disabled source, invalid config, unsupported format, transport failure, oversized response and invalid catalog.

Example integration:

```cpp
hub::CatalogSource source{
    "my-site", "My catalog",
    "https://my-site.example/api/catalog-v1.json"
};

hub::CatalogFetch fetch = /* platform HTTPS GET implementation */;
hub::Catalog catalog;
hub::CatalogRefreshError error;
if (!hub::refresh_catalog_from_source(source, fetch, catalog, &error)) {
    // Keep the previous catalog and report the specific error.
}
```

The example host is a placeholder. The transport callback must validate TLS certificates, restrict redirects, apply connection/read timeouts, and enforce a response-size cap while receiving data (the core also checks the final body size). The callback is a test seam and platform boundary; no live HTTP implementation is bundled yet.

## Trust and security

Sources start as `unverified`. A `pinned` state is only a declaration that the user has pinned a publisher identity; cryptographic signature verification is not implemented. HTTPS protects the connection but does not prove that the publisher is trustworthy. Do not mark a source verified based on HTTPS, popularity or peer count.

Never use remote titles or IDs as filesystem paths. A catalog entry does not imply package compatibility or installation support. Only list content the source owner is authorized to distribute.
