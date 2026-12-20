#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>
#include <stdio.h>
#include "sconf.h"

#define BUFFSZ 1024
#define assert_sconf_dump_equal(s, e) \
		_assert_sconf_dump_equal(s, e, __FILE__, __LINE__)

static void
_assert_sconf_dump_equal(struct sconf *sexp, const char *expected,
						const char * const file, const int line)
{
	char buf[BUFFSZ] = { 0 };
	FILE *fp;

	fp = tmpfile();
	assert_non_null(fp);
	sconf_dump(fp, sexp);
	rewind(fp);
	assert_true(fread(buf, 1, BUFFSZ - 1, fp) > 0);
	fclose(fp);
	_assert_string_equal(buf, expected, file, line);
}

static void
test_dump(void **state)
{
	struct sconf *sexp;
	const char *str = "(seq 1 2 3 \"???\")";

	(void)state;
	sexp = sconf_parse(str);
	assert_non_null(sexp);
	assert_sconf_dump_equal(sexp, str);

	sconf_destroy(sexp);
}

static void
test_dump_bool(void **state)
{
	struct sconf *sexp;
	const char *input = "yes no true false";
	const char *expected = "(true false true false)";

	(void)state;
	sexp = sconf_parse(input);
	assert_non_null(sexp);
	assert_sconf_dump_equal(sexp, expected);

	sconf_destroy(sexp);
}

static void
test_dump_parse_back(void **state)
{
	struct sconf *s1;
	struct sconf *s2;
	struct sconf *tmp;
	FILE *fp;

	fp = tmpfile();
	assert_non_null(fp);
	s1 = sconf_parse("(1.0 -0.0 (pi 3.14) (nl \\newline) 0xA)");
	assert_non_null(s1);
	sconf_dump(fp, s1);

	/* read back */
	s2 = sconf_load(fp);
	assert_non_null(s2);

	assert_true(sconf_is_list(s2));
	tmp = sconf_list_first(s2);
	assert_true(sconf_is_double(tmp));
	assert_double_equal(tmp->value.as_double, 1.0, 0.00004);

	tmp = sconf_list_at(s2, 1);
	assert_true(sconf_is_double(tmp));
	assert_double_equal(tmp->value.as_double, -0.0, 0.00004);

	tmp = sconf_get(s2, "pi");
	assert_true(sconf_is_double(tmp));
	assert_double_equal(tmp->value.as_double, 3.14, 0.00004);

	tmp = sconf_get(s2, "nl");
	assert_true(sconf_is_char(tmp));
	assert_int_equal(tmp->value.as_int, '\n');

	tmp = sconf_list_at(s2, 4);
	assert_true(sconf_is_int(tmp));
	assert_int_equal(tmp->value.as_int, 0xA);

	sconf_destroy(s2);
	sconf_destroy(s1);
	fclose(fp);
}

int
main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test(test_dump),
		cmocka_unit_test(test_dump_bool),
		cmocka_unit_test(test_dump_parse_back),
	};

	cmocka_set_message_output(CM_OUTPUT_TAP);

	return (cmocka_run_group_tests(tests, NULL, NULL));
}