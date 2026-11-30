// Fuzz libuuu's block-map reader, load_bmap() (bmap.cpp): what `FB: flash -bmap <file>`
// (or the <image>.bmap picked up next to an image) parses before flashing. The input is
// written to a scratch "in.bmap", loaded through libuuu's file layer and parsed by
// tinyxml2 plus parse_image_size / parse_block_size / parse_blocks_count /
// parse_block_map; the resulting map is then queried with bmap_t::is_mapped_block(), as
// the flash path does for every block. No USB transport is involved.
#include "common.h"
#include "bmap.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
	uuu_fuzz_init_scratch();
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	ScratchCwd cwd;
	// Known upstream hang, kept as a reproducer in mayhem/fuzz_bmap/known-findings/
	// empty-bmap-hang: load_bmap() on an empty file never returns (libuuu's async
	// get_file_buffer() load of a 0-byte file). libFuzzer always executes the empty input
	// first, so without this check the target never gets past its first execution. Every
	// non-empty input, including 1-byte and truncated XML, goes to libuuu.
	if (size == 0)
		return -1;
	std::string name = g_scratch + "/in.bmap";
	if (!uuu_fuzz_write_file(name, data, size))
		return 0;

	bmap_t b;
	if (load_bmap(name, b) == 0) {
		// The flash loop walks block indices in order; probe a bounded prefix plus a few
		// indices around the declared end (blocks_count comes from the input).
		size_t n = b.blocks_count();
		volatile size_t mapped = 0;
		for (size_t i = 0; i < n && i < 4096; i++)
			mapped += b.is_mapped_block(i);
		for (size_t i = (n > 2 ? n - 2 : 0); i < n + 2; i++)
			mapped += b.is_mapped_block(i);
		(void)mapped;
	}

	uuu_fuzz_reset_state();
	unlink(name.c_str());
	return 0;
}
