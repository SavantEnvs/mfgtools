// Fuzz the uuu script / command parser (libuuu cmd.cpp) through the public C API,
// always in DRY mode: commands are created, parsed and dumped, never run (a non-dry
// SH/SHELL/'<' command would popen() its text, and non-dry protocol commands need a
// USB device). Reaches create_cmd_obj, every CmdBase::parser (FB*/SDP*/SDPS/_ALL:),
// CmdEnv @VAR@ expansion, CmdIf, check_version and insert_one_cmd.
#include "common.h"

extern "C" int LLVMFuzzerInitialize(int *, char ***)
{
	uuu_fuzz_init_scratch();
	// A fixed environment variable so @UUU_FUZZ_VAR@ expansions have a value.
	setenv("UUU_FUZZ_VAR", "fuzzvalue", 1);
	return 0;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	ScratchCwd cwd;
	if (uuu_fuzz_mentions_http(data, size))
		return -1;

	// uuu_run_cmd_script takes a NUL-terminated script (it calls strlen()).
	std::string script((const char *)data, size);

	// 1) whole script: parser_cmd_list_file + per-line insert_one_cmd, then dump.
	if (uuu_run_cmd_script(script.c_str(), 1) == 0)
		uuu_wait_uuu_finish(0, 1);

	// 2) each line as a single command (run_cmd dry path: parser() + dump()).
	size_t start = 0;
	int lines = 0;
	while (start <= script.size() && lines < 64) {
		size_t end = script.find('\n', start);
		if (end == std::string::npos)
			end = script.size();
		std::string line = script.substr(start, end - start);
		line.erase(std::remove(line.begin(), line.end(), '\0'), line.end());
		if (!line.empty())
			uuu_run_cmd(line.c_str(), 1);
		start = end + 1;
		lines++;
	}

	uuu_fuzz_reset_state();
	return 0;
}
