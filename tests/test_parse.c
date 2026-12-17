#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>
#include <string.h>
#include "sconf.h"

static void
test_parse_empty_list(void **state)
{
	const char *str = "()";
	struct sconf *s;

	(void)state;
	s = sconf_parse(str);
	assert_non_null(s);
	assert_int_equal(s->type, SCONF_T_LIST);
	assert_null(s->value.as_child);

	sconf_destroy(s);
}

static void
test_parse_comment_nil(void **state)
{
	const char *str = "; just nil with comment\nnil ; :)";
	struct sconf *s;

	(void)state;
	s = sconf_parse(str);
	assert_non_null(s);
	assert_int_equal(s->type, SCONF_T_NIL);

	sconf_destroy(s);
}

static void
test_parse_bool(void **state)
{
	const char *boolkeywords[4] = {
		"true",
		"yes",
		"false",
		"no"
	};
	struct sconf *s;
	int i;

	(void)state;
	for (i = 0; i < 4; i++)
	{
		s = sconf_parse(boolkeywords[i]);
		assert_non_null(s);
		assert_int_equal(s->type, SCONF_T_BOOL);
		assert_int_equal(s->value.as_int,
						 (i >= 2) ? SCONF_FALSE : SCONF_TRUE);
		sconf_destroy(s);
	}
}

static void
test_parse_list(void **state)
{
	const char *str = "( ; a list with multiple elem\n" \
		"true false ; some bool\n" \
		"random_sym ; a random symbol\n" \
		"no)";
	struct sconf *s;

	(void)state;
	s = sconf_parse(str);
	assert_non_null(s);
	assert_int_equal(s->type, SCONF_T_LIST);
	assert_non_null(s->value.as_child);
	assert_int_equal(sconf_list_size(s), 4);

	sconf_destroy(s);
}

static void
test_parse_list_with_sublist(void **state)
{
	const char *str = "(sym () () ())";
	struct sconf *s;

	(void)state;
	s = sconf_parse(str);
	assert_non_null(s);
	assert_int_equal(s->type, SCONF_T_LIST);
	assert_non_null(s->value.as_child);
	assert_int_equal(sconf_list_size(s), 4);

	sconf_destroy(s);
}

static void
test_parse_int(void **state)
{
	const char *str = "-123456";
	struct sconf *s;

	(void)state;
	s = sconf_parse(str);
	assert_non_null(s);
	assert_int_equal(s->type, SCONF_T_INT);
	assert_int_equal(s->value.as_int, -123456);

	sconf_destroy(s);
}

static void
test_parse_double(void **state)
{
	struct sconf *s;

	(void)state;
	s = sconf_parse("3.14");
	assert_non_null(s);
	assert_int_equal(s->type, SCONF_T_DOUBLE);
	assert_double_equal(s->value.as_double, 3.14, 0.00004);
	sconf_destroy(s);

	s = sconf_parse("-.5");
	assert_non_null(s);
	assert_int_equal(s->type, SCONF_T_DOUBLE);
	assert_double_equal(s->value.as_double, -0.5, 0.00004);
	sconf_destroy(s);
}

static void
test_parse_int_base16(void **state)
{
	const char *str = "0xFF";
	struct sconf *s;

	(void)state;
	s = sconf_parse(str);
	assert_non_null(s);
	assert_int_equal(s->type, SCONF_T_INT);
	assert_int_equal(s->value.as_int, 255);

	sconf_destroy(s);
}

static void
test_parse_string(void **state)
{
	const char *input = "\"Hello, world\\n\"";
	const char *expected = "Hello, world\n";
	struct sconf *s;

	(void)state;
	s = sconf_parse(input);
	assert_non_null(s);
	assert_int_equal(s->type, SCONF_T_STRING);
	assert_string_equal(s->value.as_string, expected);

	sconf_destroy(s);
}

static void
test_parse_list_of_string(void **state)
{
	const char *str = "(\"lol\" \"lulz\" \"all your base belong to us\")";
	struct sconf *s;

	(void)state;
	s = sconf_parse(str);
	assert_non_null(s);
	assert_int_equal(s->type, SCONF_T_LIST);
	assert_int_equal(sconf_list_size(s), 3);

	sconf_destroy(s);
}

static void
test_parse_char(void **state)
{
	struct sconf *s;

	(void)state;
	s = sconf_parse("\\o");
	assert_non_null(s);
	assert_int_equal(s->type, SCONF_T_CHAR);
	assert_int_equal(s->value.as_int, 'o');
	sconf_destroy(s);

	s = sconf_parse("\\;");
	assert_non_null(s);
	assert_int_equal(s->type, SCONF_T_CHAR);
	assert_int_equal(s->value.as_int, ';');
	sconf_destroy(s);
}

static void
test_parse_named_char(void **state)
{
	struct sconf *s;

	(void)state;
	s = sconf_parse("\\newline");
	assert_non_null(s);
	assert_int_equal(s->type, SCONF_T_CHAR);
	assert_int_equal(s->value.as_int, '\n');
	sconf_destroy(s);

	s = sconf_parse("\\space");
	assert_non_null(s);
	assert_int_equal(s->type, SCONF_T_CHAR);
	assert_int_equal(s->value.as_int, ' ');
	sconf_destroy(s);
}

static void
test_parse_errors(void **state)
{
	const struct {
		const char *str;
		enum sconf_error err;
	} errors[] = {
		{ "(true false", SCONF_ERR_EOF },
		{ "    ; blank", SCONF_ERR_EOF },
		{ "\"unterminated string", SCONF_ERR_EOF },
		{ "\\", SCONF_ERR_EOF },
		{ ")", SCONF_ERR_SYNTAX },
		{ "9999999999999", SCONF_ERR_RANGE },
		{ "1e99999", SCONF_ERR_RANGE },
		{ "\\foobar", SCONF_ERR_SYNTAX },
		{ NULL, SCONF_OK }
	};
	size_t idx;

	(void)state;
	for (idx = 0; errors[idx].str != NULL; idx++)
	{
		assert_null(sconf_parse(errors[idx].str));
		assert_int_equal(sconf_get_last_error(), errors[idx].err);
	}
}

static void
test_parse_error_depth(void **state)
{
	char str[4001];

	(void)state;
	memset(str, '(', 4000);
	str[4000] = '\0';

	assert_null(sconf_parse(str));
	assert_int_equal(sconf_get_last_error(), SCONF_ERR_DEPTH);
}

static void
test_parse_atom(void **state)
{
	const char *syms[] = {
		"-",
		"-foo",
		"->", 
		"123sym",
		"255.255.255.255",
		"foobar",
		NULL
	};
	struct sconf *s;
	size_t idx;

	(void)state;
	for (idx = 0; syms[idx] != NULL; idx++)
	{
		s = sconf_parse(syms[idx]);
		assert_non_null(s);
		assert_int_equal(s->type, SCONF_T_SYMBOL);
		assert_string_equal(s->value.as_string, syms[idx]);
		sconf_destroy(s);
	}

	s = sconf_parse("1e-5");
	assert_true(sconf_is_double(s));
	sconf_destroy(s);

	s = sconf_parse("(a; comment\n\"\xff\")");
	assert_true(sconf_is_list(s));
	assert_int_equal(sconf_list_size(s), 2);
	sconf_destroy(s);
}

static void
test_load(void **state)
{
	struct sconf *s;
	FILE *fp;

	(void)state;
	fp = tmpfile();
	fputs("(a b)", fp);
	s = sconf_load(fp);
	assert_int_equal(sconf_list_size(s), 2);
	sconf_destroy(s);
	fclose(fp);
}

static void
test_parse_empty_input(void **state)
{
	(void)state;
	assert_null(sconf_parse(""));
	assert_int_equal(sconf_get_last_error(), SCONF_ERR_EOF);
}

static void
test_parse_implicit_list(void **state)
{
	struct sconf *s;

	(void)state;
	s = sconf_parse("(host \"localhost\") (port 800)(flag)");
	assert_non_null(s);
	assert_int_equal(sconf_list_size(s), 3);
}

int
main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test(test_parse_empty_list),
		cmocka_unit_test(test_parse_comment_nil),
		cmocka_unit_test(test_parse_bool),
		cmocka_unit_test(test_parse_list),
		cmocka_unit_test(test_parse_list_with_sublist),
		cmocka_unit_test(test_parse_int),
		cmocka_unit_test(test_parse_double),
		cmocka_unit_test(test_parse_int_base16),
		cmocka_unit_test(test_parse_string),
		cmocka_unit_test(test_parse_list_of_string),
		cmocka_unit_test(test_parse_char),
		cmocka_unit_test(test_parse_named_char),
		cmocka_unit_test(test_parse_atom),
		cmocka_unit_test(test_parse_error_depth),
		cmocka_unit_test(test_parse_errors),
		cmocka_unit_test(test_load),
		cmocka_unit_test(test_parse_empty_input),
		cmocka_unit_test(test_parse_implicit_list),
	};

	cmocka_set_message_output(CM_OUTPUT_TAP);

	return (cmocka_run_group_tests(tests, NULL, NULL));
}
