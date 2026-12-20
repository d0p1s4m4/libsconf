#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <setjmp.h>
#include <cmocka.h>
#include "sconf.h"

static void
test_new_symbol(void **state)
{
	struct sconf *s;

	(void)state;
	s = sconf_new_symbol("abc");
	assert_non_null(s);
	sconf_destroy(s);

	assert_null(sconf_new_symbol("\\a"));
	assert_null(sconf_new_symbol("foo bar"));
	assert_null(sconf_new_symbol(NULL));
	assert_null(sconf_new_symbol(""));
	assert_null(sconf_new_symbol("nil"));
	assert_null(sconf_new_symbol("yes"));
	assert_null(sconf_new_symbol("0.0"));
	assert_null(sconf_new_symbol("123"));
}

static void
test_new_list_with(void **state)
{
	struct sconf *lst1;
	struct sconf *lst2;
	struct sconf *itm1;
	struct sconf *itm2;

	itm1 = sconf_new_bool(SCONF_TRUE);
	itm2 = sconf_new_bool(SCONF_FALSE);

	lst1 = sconf_new_list_with(itm1, SCONF_END);
	assert_non_null(lst1);
	assert_int_equal(sconf_list_size(lst1), 1);

	lst2 = sconf_new_list_with(itm1, itm2);
	assert_null(lst2);

	assert_int_equal(sconf_list_remove(lst1, itm1), SCONF_TRUE);

	sconf_destroy(lst1);

	lst2 = sconf_new_list_with(itm1, itm2, SCONF_END);
	assert_non_null(lst2);
	assert_int_equal(sconf_list_size(lst2), 2);

	sconf_destroy(lst2);
}

static void
test_bool(void **state)
{
	struct sconf *s;

	(void)state;
	s = sconf_new_true();
	assert_true(sconf_is_true(s));

	sconf_destroy(s);

	s = sconf_new_false();
	assert_true(sconf_is_bool(s));
	assert_true(sconf_is_false(s));

	sconf_destroy(s);
}

static void
test_list(void **state)
{
	struct sconf *lst;
	struct sconf *itm1;
	struct sconf *itm2;
	struct sconf *itm3;

	(void)state;
	lst = sconf_new_list();
	assert_true(sconf_is_list(lst));
	assert_int_equal(sconf_list_size(lst), 0);

	itm1 = sconf_new_nil();
	itm2 = sconf_new_list();
	itm3 = sconf_new_int(123);

	sconf_list_appends(lst, itm1, itm2, itm3, SCONF_END);

	assert_int_equal(sconf_list_size(lst), 3);
	assert_ptr_equal(sconf_list_first(lst), itm1);
	assert_ptr_equal(sconf_list_at(lst, 1), itm2);
	assert_ptr_equal(sconf_list_at(lst, 2), itm3);

	sconf_list_remove(lst, itm2);

	assert_int_equal(sconf_list_size(lst), 2);
	assert_ptr_equal(sconf_list_at(lst, 0), itm1);
	assert_ptr_equal(sconf_list_at(lst, 1), itm3);

	sconf_list_remove(lst, itm1);

	assert_int_equal(sconf_list_size(lst), 1);
	assert_ptr_equal(sconf_list_first(lst), itm3);

	sconf_list_remove(lst, itm3);
	assert_int_equal(sconf_list_size(lst), 0);

	sconf_destroy(itm1);
	sconf_destroy(itm2);
	sconf_destroy(itm3);
	sconf_destroy(lst);
}

static void
test_find(void **state)
{
	struct sconf *config;
	struct sconf *tmp;

	(void)state;
	config = sconf_parse("((tags a b c) (flag) sym)");

	tmp = sconf_find(config, "flag");
	assert_non_null(tmp);
	assert_int_equal(sconf_list_size(tmp), 1);

	tmp = sconf_find(config, "tags");
	assert_non_null(tmp);
	assert_int_equal(sconf_list_size(tmp), 4);

	assert_null(sconf_find(config, "sym"));
	assert_null(sconf_find(config, "nonexistent"));
	assert_null(sconf_find(config, NULL));

	sconf_destroy(config);
}

void
test_get(void **state)
{
	struct sconf *config;
	struct sconf *tmp;

	(void)state;
	config = sconf_parse("((host \"localhost\") (port 8080))");

	tmp = sconf_get(config, "host");
	assert_non_null(tmp);
	assert_true(sconf_is_string(tmp));
	assert_string_equal(sconf_as_string(tmp), "localhost");

	tmp = sconf_get(config, "port");
	assert_non_null(tmp);
	assert_true(sconf_is_int(tmp));
	assert_int_equal(tmp->value.as_int, 8080);

	assert_null(sconf_get(config, "nonexistent"));
	assert_null(sconf_get(config, NULL));

	sconf_destroy(config);
}

void
test_list_prepend(void **state)
{
	struct sconf *lst;
	struct sconf *itm1;
	struct sconf *itm2;
	struct sconf *itm3;

	(void)state;
	lst = sconf_new_list();
	itm1 = sconf_new_int(1);
	itm2 = sconf_new_int(2);
	itm3 = sconf_new_int(3);

	sconf_list_prepend(lst, itm3);
	assert_int_equal(sconf_list_size(lst), 1);

	sconf_list_prepend(lst, itm2);
	assert_int_equal(sconf_list_size(lst), 2);

	sconf_list_prepend(lst, itm1);
	assert_int_equal(sconf_list_size(lst), 3);

	assert_ptr_equal(sconf_list_at(lst, 0), itm1);
	assert_ptr_equal(sconf_list_at(lst, 1), itm2);
	assert_ptr_equal(sconf_list_at(lst, 2), itm3);

	sconf_destroy(lst);
}

static void
test_set(void **state)
{
	struct sconf *config;

	(void)state;
	config = sconf_parse("((host \"none\") (tags a b c) (flag))");

	/* new key */
	assert_true(sconf_set(config, "port", sconf_new_int(8080)));
	assert_int_equal(sconf_list_size(config), 4);

	sconf_destroy(config);
}

static void
test_equal(void **state)
{
	struct sconf *s1;
	struct sconf *s2;
	const char *str = "((host \"none\") (tags a b c) (flag) 123 3.14)";


	s1 = sconf_new_symbol("a");
	s2 = sconf_new_symbol("a");

	assert_true(sconf_equal(s1, s2));

	sconf_destroy(s2);
	s2 = sconf_new_nil();
	assert_false(sconf_equal(s1, s2));

	sconf_destroy(s2);
	sconf_destroy(s1);

	s1 = sconf_parse(str);
	s2 = sconf_parse(str);

	assert_true(sconf_equal(s1, s2));

	sconf_destroy(s2);
	sconf_destroy(s1);
}

int
main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test(test_new_symbol),
		cmocka_unit_test(test_new_list_with),
		cmocka_unit_test(test_bool),
		cmocka_unit_test(test_list),
		cmocka_unit_test(test_find),
		cmocka_unit_test(test_get),
		cmocka_unit_test(test_list_prepend),
		cmocka_unit_test(test_set),
		cmocka_unit_test(test_equal),
	};

	cmocka_set_message_output(CM_OUTPUT_TAP);

	return (cmocka_run_group_tests(tests, NULL, NULL));
}