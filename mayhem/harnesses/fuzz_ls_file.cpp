// Fuzz libuuu's container readers through uuu_for_each_ls_file(): the input's first
// byte selects the container type, the rest is written to a scratch file with that
// extension, and libuuu lists it ("<file>.<ext>/"), parsing it with zip.cpp
// (Zip::Open / zip64 directory), tar.cpp (Tar::Open) or fat.cpp (Fat::Open + dir walk).
#include "common.h"

static const char *kExt[] = { "zip", "tar", "sdcard" };

static int count_cb(const char *path, void *p)
{
	(*(size_t *)p) += strlen(path) + 1;
	return 0;
}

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
	const char *ext = kExt[data[0] % (sizeof(kExt) / sizeof(kExt[0]))];
	std::string name = g_scratch + "/in." + ext;
	if (!uuu_fuzz_write_file(name, data + 1, size - 1))
		return 0;

	size_t total = 0;
	std::string path = name + "/";
	uuu_for_each_ls_file(count_cb, path.c_str(), &total);

	uuu_fuzz_reset_state();
	unlink(name.c_str());
	return 0;
}
