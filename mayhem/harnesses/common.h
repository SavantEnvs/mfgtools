// Shared helpers for the mfgtools (libuuu) fuzz harnesses.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <string>
#include <algorithm>
#include "libuuu.h"

// Internal libuuu helper (buffer.cpp, non-static): drops the global file cache so
// every input starts from an empty cache (the cache is keyed by name + mtime).
void clean_up_filemap();
// Internal libuuu helper (buffer.cpp): uuu_auto_detect_file() points the global
// "current directory" at the container it opened; reset it so the next input
// resolves paths from scratch.
void set_current_dir(const std::string &dir);

static void uuu_fuzz_reset_state()
{
	uuu_run_cmd_script(" ", 1); // clears the global command map (" ": an empty script trips
	                            // DataBuffer's memcpy(NULL, p, 0) on every input)
	clean_up_filemap();
	set_current_dir("");
}

// Scratch directory under $TMPDIR, created once. Each input runs with the cwd set to it
// (ScratchCwd) so relative paths named by an input resolve there and never in the
// read-only image; the caller's cwd is restored afterwards, because libFuzzer resolves
// relative corpus/input paths (as Mayhem passes them) against it between inputs.
static std::string g_scratch;
static void uuu_fuzz_init_scratch()
{
	if (!g_scratch.empty())
		return;
	const char *t = getenv("TMPDIR");
	std::string tmpl = std::string(t && *t ? t : "/tmp") + "/uuufuzzXXXXXX";
	char *d = mkdtemp(&tmpl[0]);
	if (!d)
		abort();
	g_scratch = d;
	// quiet libuuu: no notify callback is registered, nothing is printed.
}

#include <fcntl.h>
struct ScratchCwd {
	int saved;
	ScratchCwd() : saved(open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC))
	{
		if (chdir(g_scratch.c_str()))
			abort();
	}
	~ScratchCwd()
	{
		if (saved >= 0) {
			if (fchdir(saved))
				abort();
			close(saved);
		}
	}
};

// libuuu resolves any path starting with HTTP:// or HTTPS:// (case-insensitive,
// after quote removal and '\\' -> '/'; FSNetwork::split in buffer.cpp) through a live
// TCP connection (FSHttp/FSHttps). The harness has no network peer, so inputs that
// contain such a prefix are rejected; anything else that merely mentions "http"
// (comments, variable or member names) is kept.
static bool uuu_fuzz_mentions_http(const uint8_t *data, size_t size)
{
	std::string s;
	s.reserve(size);
	for (size_t i = 0; i < size; i++) {
		char c = (char)data[i];
		if (c == '"' || c == '\'')
			continue;
		if (c == '\\')
			c = '/';
		s.push_back((char)toupper((unsigned char)c));
	}
	return s.find("HTTP:/") != std::string::npos || s.find("HTTPS:/") != std::string::npos;
}

static bool uuu_fuzz_write_file(const std::string &name, const uint8_t *data, size_t size)
{
	FILE *f = fopen(name.c_str(), "wb");
	if (!f)
		return false;
	bool ok = fwrite(data, 1, size, f) == size;
	fclose(f);
	return ok;
}
