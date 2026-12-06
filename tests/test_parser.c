#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <cmocka.h>

// functions are static. include .c file so test can see them
#include "../src/parser.c"

#define TEST(name) static void name(void **state __attribute__((unused)))

// ===== parse_servers (CC 19) =====
// malloc fail and "&& valuestring" branches: test cannot reach

static Servers *s;

// clean up after each test
static int cleanup(void **state __attribute__((unused))) {
	free_servers(s);
	s = NULL;
	return 0;
}

TEST(ps_null) {
	s = parse_servers(NULL);
	assert_null(s);
}

TEST(ps_bad_json) {
	s = parse_servers("[{\"id\":1,");
	assert_null(s);
}

TEST(ps_not_array) {
	s = parse_servers("{\"id\":1}");
	assert_null(s);
}

TEST(ps_empty_array) {
	s = parse_servers("[]");
	assert_null(s);
}

TEST(ps_all_fields) {
	s = parse_servers("[{\"id\":42,\"country\":\"Lithuania\",\"provider\":\"Telia\","
	                  "\"host\":\"speed.telia.lt\",\"ip\":\"1.2.3.4\",\"port\":5060}]");
	assert_int_equal(s->count, 1);
	assert_int_equal(s->items[0].id, 42);
	assert_string_equal(s->items[0].country, "Lithuania");
	assert_string_equal(s->items[0].provider, "Telia");
	assert_string_equal(s->items[0].host, "speed.telia.lt");
	assert_string_equal(s->items[0].ip, "1.2.3.4");
	assert_int_equal(s->items[0].port, 5060);
}

TEST(ps_three_servers) {
	s = parse_servers("[{\"id\":1},{\"id\":2},{\"id\":3}]");
	assert_int_equal(s->count, 3);
	assert_int_equal(s->items[2].id, 3);
}

TEST(ps_id_is_string) {
	s = parse_servers("[{\"id\":\"7\"}]");
	assert_int_equal(s->items[0].id, 0);
}

TEST(ps_no_provider) {
	s = parse_servers("[{\"id\":1}]");
	assert_string_equal(s->items[0].provider, "");
}

TEST(ps_provider_is_number) {
	s = parse_servers("[{\"provider\":123}]");
	assert_string_equal(s->items[0].provider, "");
}

// no host, no port -> port 0
TEST(ps_no_host_no_port) {
	s = parse_servers("[{\"id\":1}]");
	assert_string_equal(s->items[0].host, "");
	assert_int_equal(s->items[0].port, 0);
}

TEST(ps_port_field) {
	s = parse_servers("[{\"host\":\"a.lt\",\"port\":8443}]");
	assert_int_equal(s->items[0].port, 8443);
}

// weird, but works like this now: port given -> host not split
TEST(ps_port_field_host_not_split) {
	s = parse_servers("[{\"host\":\"a.lt:1234\",\"port\":9000}]");
	assert_string_equal(s->items[0].host, "a.lt:1234");
	assert_int_equal(s->items[0].port, 9000);
}

TEST(ps_port_from_host) {
	s = parse_servers("[{\"host\":\"a.lt:5060\"}]");
	assert_string_equal(s->items[0].host, "a.lt");
	assert_int_equal(s->items[0].port, 5060);
}

TEST(ps_host_no_port) {
	s = parse_servers("[{\"host\":\"a.lt\"}]");
	assert_int_equal(s->items[0].port, 8080);
}

TEST(ps_ip_is_number) {
	s = parse_servers("[{\"ip\":1234}]");
	assert_string_equal(s->items[0].ip, "");
}

TEST(ps_no_country) {
	s = parse_servers("[{\"id\":1}]");
	assert_string_equal(s->items[0].country, "");
}

// name too long -> cut to 63
TEST(ps_long_provider) {
	char json[256];
	snprintf(json, sizeof(json), "[{\"provider\":\"%0100d\"}]", 0);
	s = parse_servers(json);
	assert_int_equal(strlen(s->items[0].provider), 63);
}

// weird, but works like this now: 42 not object, still counted
TEST(ps_not_object) {
	s = parse_servers("[42, {\"id\":5}]");
	assert_int_equal(s->count, 2);
	assert_int_equal(s->items[0].id, 0);
	assert_int_equal(s->items[1].id, 5);
}

TEST(ps_speeds_zero) {
	s = parse_servers("[{\"id\":1}]");
	assert_true(s->items[0].download_speed_mbps == 0.0);
	assert_true(s->items[0].upload_speed_mbps == 0.0);
}

// ===== seperate_host_port (CC 12) =====
// "start != hostname" never true. dead code, test cannot reach

static char host[128];
static int port;

// put text, port 0, split
static void split(const char *text) {
	strcpy(host, text);
	port = 0;
	seperate_host_port(host, &port);
}

TEST(shp_null) {
	port = 1234;
	seperate_host_port(NULL, &port);
	assert_int_equal(port, 1234);
}

// weird, but works like this now: empty -> port not changed
TEST(shp_empty) {
	host[0] = '\0';
	port = 1234;
	seperate_host_port(host, &port);
	assert_int_equal(port, 1234);
}

// port NULL -> host still cut
TEST(shp_port_null) {
	strcpy(host, "a.lt:80");
	seperate_host_port(host, NULL);
	assert_string_equal(host, "a.lt");
}

TEST(shp_only_host) {
	split("a.lt");
	assert_string_equal(host, "a.lt");
	assert_int_equal(port, 8080);
}

TEST(shp_host_port) {
	split("a.lt:5060");
	assert_string_equal(host, "a.lt");
	assert_int_equal(port, 5060);
}

TEST(shp_host_port_path) {
	split("a.lt:5060/speedtest");
	assert_string_equal(host, "a.lt");
	assert_int_equal(port, 5060);
}

TEST(shp_host_path) {
	split("a.lt/speedtest");
	assert_string_equal(host, "a.lt");
	assert_int_equal(port, 8080);
}

// ":" after "/" -> not port
TEST(shp_colon_after_slash) {
	split("a.lt/path:99");
	assert_string_equal(host, "a.lt");
	assert_int_equal(port, 8080);
}

TEST(shp_port_0) {
	split("a.lt:0");
	assert_string_equal(host, "a.lt");
	assert_int_equal(port, 8080);
}

TEST(shp_port_too_big) {
	split("a.lt:65536");
	assert_int_equal(port, 8080);
}

TEST(shp_port_max) {
	split("a.lt:65535");
	assert_int_equal(port, 65535);
}

// weird, but works like this now: letters -> 8080
TEST(shp_port_letters) {
	split("a.lt:abc");
	assert_string_equal(host, "a.lt");
	assert_int_equal(port, 8080);
}

int main(void) {
	const struct CMUnitTest tests[] = {
	    cmocka_unit_test_teardown(ps_null, cleanup),
	    cmocka_unit_test_teardown(ps_bad_json, cleanup),
	    cmocka_unit_test_teardown(ps_not_array, cleanup),
	    cmocka_unit_test_teardown(ps_empty_array, cleanup),
	    cmocka_unit_test_teardown(ps_all_fields, cleanup),
	    cmocka_unit_test_teardown(ps_three_servers, cleanup),
	    cmocka_unit_test_teardown(ps_id_is_string, cleanup),
	    cmocka_unit_test_teardown(ps_no_provider, cleanup),
	    cmocka_unit_test_teardown(ps_provider_is_number, cleanup),
	    cmocka_unit_test_teardown(ps_no_host_no_port, cleanup),
	    cmocka_unit_test_teardown(ps_port_field, cleanup),
	    cmocka_unit_test_teardown(ps_port_field_host_not_split, cleanup),
	    cmocka_unit_test_teardown(ps_port_from_host, cleanup),
	    cmocka_unit_test_teardown(ps_host_no_port, cleanup),
	    cmocka_unit_test_teardown(ps_ip_is_number, cleanup),
	    cmocka_unit_test_teardown(ps_no_country, cleanup),
	    cmocka_unit_test_teardown(ps_long_provider, cleanup),
	    cmocka_unit_test_teardown(ps_not_object, cleanup),
	    cmocka_unit_test_teardown(ps_speeds_zero, cleanup),

	    cmocka_unit_test(shp_null),
	    cmocka_unit_test(shp_empty),
	    cmocka_unit_test(shp_port_null),
	    cmocka_unit_test(shp_only_host),
	    cmocka_unit_test(shp_host_port),
	    cmocka_unit_test(shp_host_port_path),
	    cmocka_unit_test(shp_host_path),
	    cmocka_unit_test(shp_colon_after_slash),
	    cmocka_unit_test(shp_port_0),
	    cmocka_unit_test(shp_port_too_big),
	    cmocka_unit_test(shp_port_max),
	    cmocka_unit_test(shp_port_letters),
	};
	return cmocka_run_group_tests(tests, NULL, NULL);
}
