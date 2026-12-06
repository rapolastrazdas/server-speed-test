// locator.c first. it sets _POSIX_C_SOURCE itself
#include "../src/locator.c"

#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <cmocka.h>

#define TEST(name) static void name(void **state __attribute__((unused)))

// ===== is_public_ip (CC 11) =====
// one test for one if. no network

// text -> IP -> public or not
static bool is_public(const char *ip) {
	struct in_addr addr;
	inet_pton(AF_INET, ip, &addr);
	return is_public_ip(&addr);
}

TEST(null) {
	assert_false(is_public_ip(NULL));
}

TEST(ip_127) {
	assert_false(is_public("127.0.0.1"));
}

TEST(ip_10) {
	assert_false(is_public("10.20.30.40"));
}

TEST(ip_172_16) {
	assert_false(is_public("172.16.0.1"));
	assert_false(is_public("172.31.255.255"));
}

TEST(ip_192_168) {
	assert_false(is_public("192.168.1.1"));
}

TEST(ip_169_254) {
	assert_false(is_public("169.254.10.10"));
}

TEST(ip_100_64) {
	assert_false(is_public("100.64.0.1"));
	assert_false(is_public("100.127.255.255"));
}

TEST(ip_0) {
	assert_false(is_public("0.1.2.3"));
}

TEST(ip_224) {
	assert_false(is_public("224.0.0.251"));
}

TEST(ip_240) {
	assert_false(is_public("240.0.0.1"));
	assert_false(is_public("255.255.255.255"));
}

TEST(public_ip) {
	assert_true(is_public("8.8.8.8"));
}

// edges. one step outside private -> public
TEST(edge_172) {
	assert_true(is_public("172.15.255.255"));
	assert_true(is_public("172.32.0.0"));
}

TEST(edge_100) {
	assert_true(is_public("100.63.255.255"));
	assert_true(is_public("100.128.0.0"));
}

int main(void) {
	const struct CMUnitTest tests[] = {
	    cmocka_unit_test(null),
	    cmocka_unit_test(ip_127),
	    cmocka_unit_test(ip_10),
	    cmocka_unit_test(ip_172_16),
	    cmocka_unit_test(ip_192_168),
	    cmocka_unit_test(ip_169_254),
	    cmocka_unit_test(ip_100_64),
	    cmocka_unit_test(ip_0),
	    cmocka_unit_test(ip_224),
	    cmocka_unit_test(ip_240),
	    cmocka_unit_test(public_ip),
	    cmocka_unit_test(edge_172),
	    cmocka_unit_test(edge_100),
	};
	return cmocka_run_group_tests(tests, NULL, NULL);
}
