#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <cmocka.h>

#include "../src/cli.c"

#define TEST(name) static void name(void **state __attribute__((unused)))

// ===== parse_args (CC 15) =====

static Config cfg;

// run parse_args with args. NULL at end
static int run(char **argv) {
	int argc = 0;
	while (argv[argc]) argc++;
	optind = 0; // getopt has memory. reset every time
	opterr = 0; // getopt be quiet
	return parse_args(argc, argv, &cfg);
}

TEST(no_args) {
	char *argv[] = {"speedtest", NULL};
	assert_int_equal(run(argv), 0);
	assert_int_equal(cfg.mode, MODE_AUTOTEST);
	assert_null(cfg.hostname);
	assert_int_equal(cfg.port, 8080);
}

TEST(help) {
	char *argv[] = {"speedtest", "-h", NULL};
	assert_int_equal(run(argv), 0);
	assert_int_equal(cfg.mode, MODE_HELP);
}

TEST(location) {
	char *argv[] = {"speedtest", "--location", NULL};
	assert_int_equal(run(argv), 0);
	assert_int_equal(cfg.mode, MODE_LOCATION);
}

TEST(server) {
	char *argv[] = {"speedtest", "-s", NULL};
	assert_int_equal(run(argv), 0);
	assert_int_equal(cfg.mode, MODE_SERVER);
}

TEST(download) {
	char *argv[] = {"speedtest", "-d", "a.lt", NULL};
	assert_int_equal(run(argv), 0);
	assert_int_equal(cfg.mode, MODE_DOWNLOAD);
	assert_string_equal(cfg.hostname, "a.lt");
	assert_int_equal(cfg.port, 8080);
}

TEST(upload) {
	char *argv[] = {"speedtest", "-u", "a.lt", NULL};
	assert_int_equal(run(argv), 0);
	assert_int_equal(cfg.mode, MODE_UPLOAD);
	assert_string_equal(cfg.hostname, "a.lt");
}

TEST(download_with_port) {
	char *argv[] = {"speedtest", "--download", "a.lt", "9000", NULL};
	assert_int_equal(run(argv), 0);
	assert_int_equal(cfg.port, 9000);
}

TEST(port_max) {
	char *argv[] = {"speedtest", "-u", "a.lt", "65535", NULL};
	assert_int_equal(run(argv), 0);
	assert_int_equal(cfg.port, 65535);
}

// error -> returns 1

TEST(unknown_option) {
	char *argv[] = {"speedtest", "-x", NULL};
	assert_int_equal(run(argv), 1);
}

TEST(download_no_host) {
	char *argv[] = {"speedtest", "-d", NULL};
	assert_int_equal(run(argv), 1);
}

TEST(two_modes) {
	char *argv[] = {"speedtest", "-h", "-l", NULL};
	assert_int_equal(run(argv), 1);
}

TEST(port_0) {
	char *argv[] = {"speedtest", "-d", "a.lt", "0", NULL};
	assert_int_equal(run(argv), 1);
}

TEST(port_too_big) {
	char *argv[] = {"speedtest", "-d", "a.lt", "65536", NULL};
	assert_int_equal(run(argv), 1);
}

TEST(port_not_number) {
	char *argv[] = {"speedtest", "-u", "a.lt", "80a", NULL};
	assert_int_equal(run(argv), 1);
}

// -l takes no extra arg
TEST(extra_arg) {
	char *argv[] = {"speedtest", "-l", "extra", NULL};
	assert_int_equal(run(argv), 1);
}

TEST(extra_arg_after_port) {
	char *argv[] = {"speedtest", "-d", "a.lt", "80", "extra", NULL};
	assert_int_equal(run(argv), 1);
}

int main(void) {
	const struct CMUnitTest tests[] = {
	    cmocka_unit_test(no_args),
	    cmocka_unit_test(help),
	    cmocka_unit_test(location),
	    cmocka_unit_test(server),
	    cmocka_unit_test(download),
	    cmocka_unit_test(upload),
	    cmocka_unit_test(download_with_port),
	    cmocka_unit_test(port_max),
	    cmocka_unit_test(unknown_option),
	    cmocka_unit_test(download_no_host),
	    cmocka_unit_test(two_modes),
	    cmocka_unit_test(port_0),
	    cmocka_unit_test(port_too_big),
	    cmocka_unit_test(port_not_number),
	    cmocka_unit_test(extra_arg),
	    cmocka_unit_test(extra_arg_after_port),
	};
	return cmocka_run_group_tests(tests, NULL, NULL);
}
