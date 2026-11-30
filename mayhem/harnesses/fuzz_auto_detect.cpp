// Fuzz uuu_auto_detect_file(), what `uuu <file>` does: the input's first byte picks
// the container (.zip / .tar / .sdcard / plain), the rest is
// written to a scratch file, and libuuu opens "<file>/uuu.auto" inside it (zip
// inflate, tar/FAT member load) and then parses the loaded script (parser_cmd_list_file)
// or, for a raw image, builds the default SDP/SDPS boot commands. Dry dump only.
#include "common.h"

// The compressed single-stream backends (.gz/.bz2/.zst, FSCompressStream) are left out: on
// most short or malformed streams libuuu blocks forever (bzip2: Decompress spins; zstd/gz:
// FileBuffer::request_data waits on a condition variable for data past EOF of the async
// load), which stalls every fuzzing run within seconds.
static const char *kExt[] = { "zip", "tar", "sdcard", "bin" };

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
	uuu_fuzz_init_scratch();
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	ScratchCwd cwd;
	if (size < 1)
		return -1;
	// The loaded uuu.auto is a script whose file names are resolved, like those in
	// fuzz_script; keep the harness off the network the same way.
	if (uuu_fuzz_mentions_http(data, size))
		return -1;
	unsigned sel = data[0] % (sizeof(kExt) / sizeof(kExt[0]));
	std::string name = g_scratch + "/in." + kExt[sel];
	if (!uuu_fuzz_write_file(name, data + 1, size - 1))
		return 0;

	if (uuu_auto_detect_file(name.c_str()) == 0)
		uuu_wait_uuu_finish(0, 1);

	uuu_fuzz_reset_state();
	unlink(name.c_str());
	return 0;
}
