# Monocypher 4.0.2 (Ed25519 signature check of the program's updates)

Unchanged copies of these files from the Monocypher 4.0.2 release
(`monocypher-4.0.2.tar.gz` from the project's GitHub release, SHA-256
`38d07179738c0c90677dba3ceb7a7b8496bcfea758ba1a53e803fed30ae0879c`):

- `monocypher.c`, `monocypher.h` (from `src/`)
- `monocypher-ed25519.c`, `monocypher-ed25519.h` (from `src/optional/`: Ed25519 with SHA-512, as in RFC 8032)
- `LICENCE.md`: dual licence, 2-clause BSD or CC0 1.0, at your choice

PinglyMotion uses only `crypto_ed25519_check` (the signature check of an update,
`src/updateverify.cpp`); the tests also use `crypto_ed25519_key_pair` and
`crypto_ed25519_sign` to make throwaway test keys. Plain C99, no system
library, so it builds for Windows (MinGW), Linux and WebAssembly alike.

Do not edit these files. To update: copy the same files from a newer release,
put its SHA-256 here, and run the `updateverify` test.
