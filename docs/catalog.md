# Catalog model
The portable Catalog class accepts a complete list of Game records from a future source adapter. Replacement is atomic: invalid records or duplicate IDs leave the old list intact. Search currently matches title using ASCII case folding; kind is ps4 or homebrew. Unicode search, JSON parsing, source fetching and cover caching are not implemented.

Only use authorized sources. The URL check is preliminary, not a security boundary: network adapters must validate schemes, redirects, host policy and size limits before fetching. Never use a remote title or ID as a filesystem path. A catalog entry does not imply package compatibility or installation support.
