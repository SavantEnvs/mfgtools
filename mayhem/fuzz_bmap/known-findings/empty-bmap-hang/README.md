# load_bmap() never returns on an empty bmap file

`empty.bmap` (0 bytes): `load_bmap()` (libuuu/bmap.cpp) loads the file with
`get_file_buffer(filename, true)` (async). For a 0-byte file the call never returns, so
`FB: flash -bmap empty.bmap <image>` (or an empty `<image>.bmap` picked up automatically)
hangs `uuu`. Reproduce with any libuuu build: `bmap_t b; load_bmap("empty.bmap", b);` never
returns (the harness itself rejects this input, so its standalone binary does not reproduce it).

`fuzz_bmap` rejects the empty input (`return -1`) only because libFuzzer runs it first, before
any seed, so the target could not otherwise start. Every non-empty input reaches libuuu.
