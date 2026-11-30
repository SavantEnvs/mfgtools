# Uncaught std::invalid_argument from Tar::Open (libuuu/tar.cpp:75)

`crash-newline-tar` (bytes `\n\n`): selector byte `\n` picks the tar backend, so libuuu lists
a 1-byte `in.tar`. `Tar::Open` reads the first 512-byte header without checking the file
length and passes its `size` field to `std::stoll(octal_str, 0, 8)`, which throws
`std::invalid_argument`; nothing in libuuu catches it, so `uuu_for_each_ls_file()` (and the
`uuu` CLI's autocomplete, which calls it) terminates the process.

`fuzz_ls_file` does not catch it: a fuzzing run reports it as an uncaught-exception defect.
The seeds in `mayhem/fuzz_ls_file/testsuite` (well-formed zip and tar) keep the first
iterations of a run off this shallow crasher. Reproduce against upstream with any libuuu
build: `uuu_for_each_ls_file(cb, "<1-byte file>.tar/", 0)`, or
`mayhem/build/bin/fuzz_ls_file-standalone crash-newline-tar`.

This is an upstream crash, not a harness artifact: the `uuu` CLI's `main()` (`uuu/uuu.cpp`) has
no `try`/`catch`, so the same exception terminates `uuu` itself on a malformed tar header size.
`fuzz-ls-file` is kept unfiltered on purpose so the defect stays visible.
