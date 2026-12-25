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

Parser limits: 1 MiB per document, 500 games, 16 object fields, 16 nesting levels and 6,000 parsed JSON values. Version must be integer `1`. Strings support standard JSON escapes and UTF-16 surrogate pairs encoded as UTF-8. Raw string bytes are validated as UTF-8; overlong encodings, isolated continuation bytes, truncated sequences, surrogate encodings and code points above U+10FFFF are rejected.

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

hub::CatalogFetch fetch = [](const std::string& url, std::size_t max_bytes, std::string& body) {
    // Stream HTTPS response into body; abort before appending beyond max_bytes.
    return platform_https_get(url, max_bytes, body);
};
hub::Catalog catalog;
hub::CatalogRefreshError error;
if (!hub::refresh_catalog_from_source(source, fetch, catalog, &error)) {
    // Keep the previous catalog and report the specific error.
}
```

The example host is a placeholder. The transport callback receives the 1 MiB maximum as an argument and must stop reading before appending beyond it. It must also validate TLS certificates, restrict redirects, and apply connection/read timeouts (the core checks the final body size again). The host tests use an injected fake callback. The PS4 implementation lives in `src/platform/ps4_catalog_http.cpp` and uses OpenOrbis `SceNet`, `SceSsl`, `SceHttp` and `SceSysmodule`. It is compiled into the PKG but is not yet called from the UI. Its TLS callback fails closed when the SDK reports a certificate error; no insecure certificate bypass is used. Physical-console certificate, network and redirect behavior remain unverified.

## Trust and security

Sources start as `unverified`. A `pinned` state is only a declaration that the user has pinned a publisher identity; cryptographic signature verification is not implemented. HTTPS protects the connection but does not prove that the publisher is trustworthy. Do not mark a source verified based on HTTPS, popularity or peer count.

Never use remote titles or IDs as filesystem paths. A catalog entry does not imply package compatibility or installation support. Only list content the source owner is authorized to distribute.


## Loading a user catalog in the PS4 app

The SDL/PS4 UI no longer inserts fake sample entries. On PS4 it reads
`/user/data/PS4GameHub/catalog.json` at startup. On the desktop prototype the
path is the second command-line argument, defaulting to `catalog.json` in the
working directory. The file must use the schema v1 format above and be no
larger than 1 MiB. An absent, oversized or invalid file leaves the catalog
empty and is reported in the status line; it does not silently fall back to
demo URLs.

Selecting an entry with Cross currently reports that the download engine is
not implemented. A valid catalog URL is metadata only: it is not fetched as a
package, and no queue item is fabricated. This keeps the UI honest until a
bounded, resumable HTTP(S) transfer implementation and its integrity checks
are complete.


## PS4 remote catalog connection

When `/user/data/PS4GameHub/catalog.json` is absent, the PS4 app also checks
`/user/data/PS4GameHub/catalog-url.txt`. Put one HTTPS endpoint URL in that
text file (one line, maximum 2048 bytes). At startup the app initializes the
OpenOrbis HTTPS transport, fetches the schema-v1 JSON document with a 1 MiB
limit, validates it, and displays its entries. A user-provided local `catalog.json` takes
priority and is never silently replaced. The automatically seeded empty first-run
manifest is treated as a placeholder, so the configured HTTPS source is tried
instead. A failed request
leaves the catalog empty and reports a remote-catalog error. This source is
user-configured; the project does not ship a third-party game list. Use only
catalogs listing homebrew or content whose distributor is authorized to offer
it. Network/TLS behavior still requires physical-console testing.
