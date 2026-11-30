// Known-answer functional checks of libuuu's public C API (upstream ships no test
// suite). Built with normal flags by build.sh and run by test.sh. Prints one
// "PASS <name>" / "FAIL <name>" line per check.
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>
#include "libuuu.h"

void set_current_dir(const std::string &dir); // libuuu buffer.cpp

static int g_fail = 0;
static void check(const char *name, bool ok, const std::string &detail = "")
{
	printf("%s %s%s%s\n", ok ? "PASS" : "FAIL", name, detail.empty() ? "" : " : ", detail.c_str());
	if (!ok) g_fail++;
}

static int collect(const char *path, void *p)
{
	// listed as "<container path>/<member>": keep the member name only
	std::string s = path;
	size_t pos = s.find(".zip/");
	if (pos == std::string::npos) pos = s.find(".tar/");
	((std::vector<std::string> *)p)->push_back(pos == std::string::npos ? s : s.substr(pos + 5));
	return 0;
}

static std::string join(std::vector<std::string> v)
{
	std::sort(v.begin(), v.end());
	std::string s;
	for (auto &x : v) { s += x; s += ","; }
	return s;
}

static int cfg_count(const char *pro, const char *chip, const char *, uint16_t vid, uint16_t pid, uint16_t, uint16_t, void *p)
{
	int *c = (int *)p;
	if (!strcmp(pro, "SDP:") && !strcmp(chip, "MX6Q") && vid == 0x15a2 && pid == 0x0054)
		c[1]++;
	c[0]++;
	return 0;
}

static int count_cmds(uuu_notify nt, void *p)
{
	if (nt.type == uuu_notify::NOTIFY_CMD_START)
		((std::vector<std::string> *)p)->push_back(nt.str);
	return 0;
}

int main(int argc, char **argv)
{
	std::string td = argc > 1 ? argv[1] : "mayhem/testdata";
	const std::string expect = "dir/flash.bin,img.bin,uuu.auto,";

	std::vector<std::string> names;
	int r = uuu_for_each_ls_file(collect, (td + "/listing.zip/").c_str(), &names);
	check("zip_listing", r == 0 && join(names) == expect, join(names));

	names.clear();
	r = uuu_for_each_ls_file(collect, (td + "/listing.tar/").c_str(), &names);
	check("tar_listing", r == 0 && join(names) == expect, join(names));

	r = uuu_run_cmd_script("uuu_version 99.0.0\nFB: done\n", 1);
	std::string err = uuu_get_last_err_string();
	check("version_too_new_rejected", r != 0 && err.find("too old") != std::string::npos, err);

	r = uuu_run_cmd_script("uuu_version 1.0.0\nFB: getvar version\nSDP: done\n", 1);
	check("script_parses", r == 0);

	r = uuu_run_cmd("NOSUCH: thing", 1);
	err = uuu_get_last_err_string();
	check("unknown_command_rejected", r != 0 && err.find("Unknown Command") != std::string::npos, err);

	std::vector<std::string> started;
	uuu_register_notify_callback(count_cmds, &started);
	r = uuu_run_cmd("FB: ucmd setenv a b", 1);
	uuu_unregister_notify_callback(count_cmds);
	check("dry_run_cmd", r == 0 && started.size() == 1 && started[0] == "FB: ucmd setenv a b",
	      started.empty() ? "" : started[0]);

	int c[2] = {0, 0};
	uuu_for_each_cfg(cfg_count, c);
	check("config_table", c[0] > 10 && c[1] == 1, std::to_string(c[0]));

	r = uuu_auto_detect_file((td + "/script.gz").c_str());
	check("auto_detect_gz_script", r == 0);
	set_current_dir("");

	r = uuu_auto_detect_file((td + "/does-not-exist.zip").c_str());
	check("auto_detect_missing_file", r != 0);

	printf("SELFTEST DONE failures=%d\n", g_fail);
	return g_fail ? 1 : 0;
}
