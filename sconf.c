#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>
#include "sconf.h"
#ifdef HAVE_CONFIG_H
# include "config.h"
#endif /* HAVE_CONFIG_H */
#ifdef HAVE_LOCALE_H
# include <locale.h>
#endif /* HAVE_LOCALE_H */

#ifndef PACKAGE_VERSION
# define PACKAGE_VERSION "?.?.?"
#endif /* !PACKAGE_VERSION */

#ifndef SCONF_MAX_DEPTH
# define SCONF_MAX_DEPTH 512
#endif /* !SCONF_MAX_DEPTH */

static enum sconf_error sconf_last_error = SCONF_OK;

const char *
sconf_version(void)
{
	return (PACKAGE_VERSION);
}

enum sconf_error
sconf_get_last_error(void)
{
	return (sconf_last_error);
}

const char *
sconf_error_str(enum sconf_error err)
{
	switch (err)
	{
	case SCONF_OK:
		return ("ok");
	case SCONF_ERR_MALLOC:
		return ("failed to allocate memory");
	case SCONF_ERR_OUTOFBOUND:
		return ("index out of bound");
	case SCONF_ERR_NOTALIST:
		return ("object is not a list");
	case SCONF_ERR_EOF:
		return ("unexpected eof");
	case SCONF_ERR_SYNTAX:
		return ("syntax error");
	case SCONF_ERR_RANGE:
		return ("number out of range");
	case SCONF_ERR_DEPTH:
		return ("too many nested lists");
	case SCONF_ERR_IO:
		return ("I/O error");
	case SCONF_ERR_NOTFOUND:
		return ("key not found");
	case SCONF_ERR_TYPE:
		return ("value has not the requested type");
	default:
		return ("???");
	}
}

static inline struct sconf *
sconf_new(void)
{
	struct sconf *sexp;

	sexp = (struct sconf *)malloc(sizeof(struct sconf));
	if (sexp == NULL)
	{
		sconf_last_error = SCONF_ERR_MALLOC;
		return (NULL);
	}

	sexp->type = SCONF_T_NIL;
	sexp->next = NULL;
	sexp->prev = NULL;
	sexp->value.as_child = NULL;

	return (sexp);
}

struct sconf *
sconf_new_list(void)
{
	struct sconf *sexp;

	sexp = sconf_new();
	if (sexp == NULL) return (NULL);
	sexp->type = SCONF_T_LIST;
	sexp->value.as_child = NULL;

	return (sexp);
}

struct sconf *
sconf_new_list_with(struct sconf *itm, ...)
{
	struct sconf *sexp;
	struct sconf *tmp;
	va_list ap;

	sexp = sconf_new_list();
	if (sexp == NULL) return (NULL);
	if (itm == NULL) return (sexp);

	if (sconf_list_append(sexp, itm) == SCONF_FALSE)
	{
		sconf_destroy(sexp);
		return (NULL);
	}
	va_start(ap, itm);
	for (tmp = va_arg(ap, struct sconf *);
		 tmp != NULL;
		 tmp = va_arg(ap, struct sconf *))
	{
		if (!sconf_list_append(sexp, tmp))
		{
			goto err;
		}
	}
	va_end(ap);

	return (sexp);
err:
	va_end(ap);
	for (tmp = sconf_list_first(sexp); tmp != NULL; tmp = sconf_list_first(sexp))
	{
		sconf_list_remove(sexp, tmp);
	}

	sconf_destroy(sexp);
	return (NULL);
}

struct sconf *
sconf_new_int(int i)
{
	struct sconf *sexp;

	sexp = sconf_new();
	if (sexp == NULL) return (NULL);
	sexp->type = SCONF_T_INT;
	sexp->value.as_int = i;

	return (sexp);
}

struct sconf *
sconf_new_double(double d)
{
	struct sconf *sexp;

	sexp = sconf_new();
	if (sexp == NULL) return (NULL);
	sexp->type = SCONF_T_DOUBLE;
	sexp->value.as_double = d;

	return (sexp);
}

struct sconf *
sconf_new_char(char c)
{
	struct sconf *sexp;

	sexp = sconf_new();
	if (sexp == NULL) return (NULL);
	sexp->type = SCONF_T_CHAR;
	sexp->value.as_int = c;

	return (sexp);
}

struct sconf *
sconf_new_bool(enum sconf_bool b)
{
	struct sconf *sexp;

	sexp = sconf_new();
	if (sexp == NULL) return (NULL);
	sexp->type = SCONF_T_BOOL;
	sexp->value.as_int = b;

	return (sexp);
}

struct sconf *
sconf_new_true(void)
{
	return (sconf_new_bool(SCONF_TRUE));
}

struct sconf *
sconf_new_false(void)
{
	return (sconf_new_bool(SCONF_FALSE));
}

static int sym_valid(const char *sym);

struct sconf *
sconf_new_symbol(const char *sym)
{
	struct sconf *sexp;
	char *ptr;

	if (sym_valid(sym) == SCONF_FALSE)
	{
		sconf_last_error = SCONF_ERR_SYNTAX;
		return (NULL);
	}

	sexp = sconf_new();
	if (sexp == NULL) return (NULL);
	ptr = strdup(sym);
	if (ptr == NULL)
	{
		free(sexp);
		sconf_last_error = SCONF_ERR_MALLOC;
		return (NULL);
	}

	sexp->type = SCONF_T_SYMBOL;
	sexp->value.as_string = ptr;

	return (sexp);
}

struct sconf *
sconf_new_string(const char *str)
{
	struct sconf *sexp;
	char *ptr;

	if (str == NULL) str = "";
	sexp = sconf_new();
	if (sexp == NULL) return (NULL);
	ptr = strdup(str);
	if (ptr == NULL)
	{
		free(sexp);
		sconf_last_error = SCONF_ERR_MALLOC;
		return (NULL);
	}

	sexp->type = SCONF_T_STRING;
	sexp->value.as_string = ptr;

	return (sexp);
}

struct sconf *
sconf_new_nil(void)
{
	struct sconf *sexp;

	sexp = sconf_new();
	if (sexp == NULL) return (NULL);

	sexp->type = SCONF_T_NIL;
	return (sexp);
}

struct sconf *
sconf_clone(const struct sconf *sexp)
{
	struct sconf *lst;
	struct sconf *tmp;
	struct sconf *itm;

	if (sexp == NULL) return (NULL);

	switch (sexp->type)
	{
	case SCONF_T_CHAR:
		return (sconf_new_char(sexp->value.as_int));
	case SCONF_T_BOOL:
		return (sconf_new_bool(sexp->value.as_int));
	case SCONF_T_INT:
		return (sconf_new_int(sexp->value.as_int));
	case SCONF_T_SYMBOL:
		return (sconf_new_symbol(sexp->value.as_string));
	case SCONF_T_STRING:
		return (sconf_new_string(sexp->value.as_string));
	case SCONF_T_DOUBLE:
		return (sconf_new_double(sexp->value.as_double));
	case SCONF_T_NIL:
		return (sconf_new_nil());
	case SCONF_T_LIST:
		lst = sconf_new_list();
		if (lst == NULL) return (NULL);
		for (tmp = sexp->value.as_child; tmp != NULL; tmp = tmp->next)
		{
			itm = sconf_clone(tmp);
			if (sconf_list_append(lst, itm) == SCONF_FALSE)
			{
				sconf_destroy(lst);
				return (NULL);
			}
		}

		return (lst);
	}

	return (NULL);
}

int
sconf_equal(const struct sconf *s1, const struct sconf *s2)
{
	struct sconf *c1;
	struct sconf *c2;

	if (s1 == s2) return (SCONF_TRUE);
	if (s1 == NULL || s2 == NULL) return (SCONF_FALSE);

	if (s1->type != s2->type) return (SCONF_FALSE);
	switch (s1->type)
	{
	case SCONF_T_CHAR:
	case SCONF_T_INT:
	case SCONF_T_BOOL:
		return (s1->value.as_int == s2->value.as_int);
	
	case SCONF_T_STRING:
	case SCONF_T_SYMBOL:
		return (strcmp(s1->value.as_string, s2->value.as_string) == 0);

	case SCONF_T_DOUBLE:
		return (s1->value.as_double == s2->value.as_double);

	case SCONF_T_NIL:
		return (SCONF_TRUE);

	case SCONF_T_LIST:
		for (c1 = s1->value.as_child, c2 = s2->value.as_child;
			c1 != NULL && c2 != NULL;
			c1 = c1->next, c2 = c2->next)
		{
			if (sconf_equal(c1, c2) == SCONF_FALSE)
			{
				return (SCONF_FALSE);
			}
		}

		if (c1 != NULL || c2 != NULL)
		{
			return (SCONF_FALSE);
		}
		return (SCONF_TRUE);
	}

	return (SCONF_FALSE);
}

int
sconf_list_prepend(struct sconf *lst, struct sconf *itm)
{
	struct sconf *child;

	if (!sconf_is_list(lst))
	{
		sconf_last_error = SCONF_ERR_NOTALIST;
		return (SCONF_FALSE);
	}

	if (itm == NULL || itm == lst || itm->prev != NULL)
	{
		return (SCONF_FALSE);
	}

	child = lst->value.as_child;
	itm->next = child;
	itm->prev = itm;
	if (child != NULL)
	{
		itm->prev = child->prev;
		child->prev = itm;
	}
	lst->value.as_child = itm;

	return (SCONF_TRUE);
}

int
sconf_list_append(struct sconf *lst, struct sconf *itm)
{
	struct sconf *child;

	if (!sconf_is_list(lst))
	{
		sconf_last_error = SCONF_ERR_NOTALIST;
		return (SCONF_FALSE);
	}

	if (itm == NULL || itm == lst || itm->prev != NULL)
	{
		return (SCONF_FALSE);
	}

	child = lst->value.as_child;

	if (child == NULL)
	{
		lst->value.as_child = itm;
		itm->prev = itm;
	}
	else
	{
		child->prev->next = itm;
		itm->prev = child->prev;
		child->prev = itm;
	}

	return (SCONF_TRUE);
}

int
sconf_list_appends(struct sconf *lst, ...)
{
	va_list ap;
	struct sconf *itm;
	int ret;

	if (!sconf_is_list(lst))
	{
		sconf_last_error = SCONF_ERR_NOTALIST;
		return (SCONF_FALSE);
	}

	ret = SCONF_TRUE;

	va_start(ap, lst);
	for (itm = va_arg(ap, struct sconf *);
		 itm != NULL;
		 itm = va_arg(ap, struct sconf *))
	{
		if (!sconf_list_append(lst, itm))
		{
			ret = SCONF_FALSE;
			break;
		}
	}
	va_end(ap);

	return (ret);
}

int
sconf_list_remove(struct sconf *lst, struct sconf *itm)
{
	struct sconf *child;

	if (!sconf_is_list(lst))
	{
		sconf_last_error = SCONF_ERR_NOTALIST;
		return (SCONF_FALSE);
	}

	if (itm == NULL)
	{
		return (SCONF_FALSE);
	}

	child = lst->value.as_child;

	if (child == NULL)
	{
		return (SCONF_FALSE);
	}

	if (sconf_list_contains(lst, itm) == SCONF_FALSE)
	{
		return (SCONF_FALSE);
	}

	if (itm != child)
	{
		itm->prev->next = itm->next;
	}

	if (itm->next != NULL)
	{
		itm->next->prev = itm->prev;
	}

	if (itm == child)
	{
		lst->value.as_child = itm->next;
	}
	else if (itm->next == NULL)
	{
		child->prev = itm->prev;
	}

	itm->next = NULL;
	itm->prev = NULL;

	return (SCONF_TRUE);
}

int
sconf_list_delete(struct sconf *lst, struct sconf *itm)
{
	if (sconf_list_remove(lst, itm) != SCONF_TRUE)
	{
		return (SCONF_FALSE);
	}

	sconf_destroy(itm);

	return (SCONF_TRUE);
}

int
sconf_list_contains(struct sconf *lst, const struct sconf *itm)
{
	struct sconf *child;

	if (!sconf_is_list(lst))
	{
		sconf_last_error = SCONF_ERR_NOTALIST;
		return (SCONF_FALSE);
	}

	if (itm == NULL)
	{
		return (SCONF_FALSE);
	}

	for (child = lst->value.as_child; child != NULL; child = child->next)
	{
		if (child == itm) return (SCONF_TRUE);
	}

	return (SCONF_FALSE);
}

int
sconf_list_replace(struct sconf *lst, const struct sconf *olditm, struct sconf *newitm)
{
	struct sconf *cur;

	if (!sconf_is_list(lst))
	{
		sconf_last_error = SCONF_ERR_NOTALIST;
		return (SCONF_FALSE);
	}

	if (newitm == NULL || newitm == lst || newitm->prev != NULL)
	{
		return (SCONF_FALSE);
	}

	cur = lst->value.as_child;
	while (cur != NULL && cur != olditm)
	{
		cur = cur->next;
	}

	/* old itm is not in list */
	if (cur == NULL)
	{
		return (SCONF_FALSE);
	}

	newitm->next = cur->next;
	newitm->prev = (cur->prev == cur) ? newitm : cur->prev;

	if (cur == lst->value.as_child)
	{
		lst->value.as_child = newitm;
	}
	else
	{
		cur->prev->next = newitm;
	}

	if (cur->next != NULL)
	{
		cur->next->prev = newitm;
	}
	else
	{
		lst->value.as_child->prev = newitm;
	}

	cur->next = NULL;
	cur->prev = NULL;

	return (SCONF_TRUE);
}

int
sconf_list_size(const struct sconf *lst)
{
	int sz;
	struct sconf *tmp;

	if (!sconf_is_list(lst))
	{
		sconf_last_error = SCONF_ERR_NOTALIST;
		return (-1);
	}

	sz = 0;
	for (tmp = lst->value.as_child; tmp != NULL; tmp = tmp->next)
	{
		sz++;
	}

	return (sz);
}

struct sconf *
sconf_list_at(const struct sconf *lst, int idx)
{
	int curr_idx;
	struct sconf *tmp;

	if (!sconf_is_list(lst))
	{
		sconf_last_error = SCONF_ERR_NOTALIST;
		return (NULL);
	}

	if (idx < 0) goto err_outofbound;

	curr_idx = 0;
	for (tmp = lst->value.as_child; tmp != NULL; tmp = tmp->next)
	{
		if (curr_idx == idx) return (tmp);
		curr_idx++;
	}

err_outofbound:
	sconf_last_error = SCONF_ERR_OUTOFBOUND;
	return (NULL);
}

struct sconf *
sconf_list_first(const struct sconf *lst)
{
	if (sconf_list_is_empty(lst) == SCONF_TRUE)
	{
		return (NULL);
	}

	return (lst->value.as_child);
}

struct sconf *
sconf_list_last(const struct sconf *lst)
{
	if (sconf_list_is_empty(lst) == SCONF_TRUE)
	{
		return (NULL);
	}

	return (lst->value.as_child->prev);
}

int
sconf_list_is_empty(const struct sconf *lst)
{
	if (!sconf_is_list(lst))
	{
		sconf_last_error = SCONF_ERR_NOTALIST;
		return (SCONF_TRUE);
	}

	if (lst->value.as_child == NULL)
	{
		return (SCONF_TRUE);
	}

	return (SCONF_FALSE);
}

struct sconf *
sconf_find(const struct sconf *sexp, const char *key)
{
	struct sconf *child;
	struct sconf *first;

	if (!sconf_is_list(sexp))
	{
		sconf_last_error = SCONF_ERR_NOTALIST;
		return (NULL);
	}

	if (key != NULL)
	{
		for (child = sexp->value.as_child; child != NULL; child = child->next)
		{
			first = sconf_list_first(child);
			if (first == NULL)
			{
				continue;
			}

			if (sconf_is_symbol(first)
				&& strcmp(first->value.as_string, key) == 0)
			{
				return (child);
			}
		}
	}

	sconf_last_error = SCONF_ERR_NOTFOUND;
	return (NULL);
}

int
sconf_has(const struct sconf *sexp, const char *key)
{
	if (sconf_find(sexp, key) != NULL)
	{
		return (SCONF_TRUE);
	}

	return (SCONF_FALSE);
}

struct sconf *
sconf_get(const struct sconf *sexp, const char *key)
{
	struct sconf *entry;
	struct sconf *val;

	entry = sconf_find(sexp, key);
	if (entry == NULL)
	{
		return (NULL);
	}

	val = entry->value.as_child->next;
	if (val == NULL)
	{
		sconf_last_error = SCONF_ERR_NOTFOUND;
	}

	return (val);
}

int
sconf_get_int(const struct sconf *sexp, const char *key, int *out)
{
	struct sconf *val;

	val = sconf_get(sexp, key);
	if (val == NULL)
	{
		return (SCONF_FALSE);
	}

	if (!sconf_as_int(val, out))
	{
		sconf_last_error = SCONF_ERR_TYPE;
		return (SCONF_FALSE);
	}
	
	return (SCONF_TRUE);
}

int
sconf_get_double(const struct sconf *sexp, const char *key, double *out)
{
	struct sconf *val;

	val = sconf_get(sexp, key);
	if (val == NULL)
	{
		return (SCONF_FALSE);
	}

	if (!sconf_as_double(val, out))
	{
		sconf_last_error = SCONF_ERR_TYPE;
		return (SCONF_FALSE);
	}

	return (SCONF_TRUE);
}

int
sconf_get_bool(const struct sconf *sexp, const char *key, int *out)
{
	struct sconf *val;

	val = sconf_get(sexp, key);
	if (val == NULL)
	{
		return (SCONF_FALSE);
	}

	if (!sconf_as_bool(val, out))
	{
		sconf_last_error = SCONF_ERR_TYPE;
		return (SCONF_FALSE);
	}

	return (SCONF_TRUE);
}

int
sconf_get_char(const struct sconf *sexp, const char *key, char *out)
{
	struct sconf *val;

	val = sconf_get(sexp, key);
	if (val == NULL)
	{
		return (SCONF_FALSE);
	}

	if (!sconf_as_char(val, out))
	{
		sconf_last_error = SCONF_ERR_TYPE;
		return (SCONF_FALSE);
	}

	return (SCONF_TRUE);
}

int
sconf_get_string(const struct sconf *sexp, const char *key, const char **out)
{
	struct sconf *val;

	val = sconf_get(sexp, key);
	if (val == NULL)
	{
		return (SCONF_FALSE);
	}

	if (!sconf_is_string(val) && !sconf_is_symbol(val))
	{
		sconf_last_error = SCONF_ERR_TYPE;
		return (SCONF_FALSE);
	}

	if (out != NULL)
	{
		*out = val->value.as_string;
	}

	return (SCONF_TRUE);
}

int
sconf_set(struct sconf *sexp, const char *key, struct sconf *value)
{
	struct sconf *entry;
	struct sconf *sym;
	struct sconf *cur;
	struct sconf *next;

	if (!sconf_is_list(sexp))
	{
		sconf_last_error = SCONF_ERR_NOTALIST;
		return (SCONF_FALSE);
	}

	if (key == NULL || value == NULL || value == sexp
		|| value->prev != NULL || value->next != NULL)
	{
		return (SCONF_FALSE);
	}

	entry = sconf_find(sexp, key);
	if (entry != NULL)
	{
		cur = entry->value.as_child->next;
		while (cur != NULL)
		{
			next = cur->next;
			sconf_destroy(cur);
			cur = next;
		}
		entry->value.as_child->next = NULL;
		entry->value.as_child->prev = entry->value.as_child;
		sconf_list_append(entry, value);

		return (SCONF_TRUE);
	}

	entry = sconf_new_list();
	if (entry == NULL) return (SCONF_FALSE);

	sym = sconf_new_symbol(key);
	if (sym == NULL)
	{
		sconf_destroy(entry);
		return (SCONF_FALSE);
	}

	sconf_list_append(entry, sym);
	sconf_list_append(entry, value);
	sconf_list_append(sexp, entry);

	return (SCONF_TRUE);
}

int
sconf_unset(struct sconf *sexp, const char *key)
{
	struct sconf *entry;

	entry = sconf_find(sexp, key);
	if (entry == NULL)
	{
		return (SCONF_FALSE);
	}

	return (sconf_list_delete(sexp, entry));
}

void
sconf_destroy(struct sconf *sexp)
{
	struct sconf *cur;
	struct sconf *next;

	if (sexp == NULL) return;

	if (sexp->type == SCONF_T_SYMBOL
		|| sexp->type == SCONF_T_STRING)
	{
		free(sexp->value.as_string);
	}
	else if (sexp->type == SCONF_T_LIST)
	{
		cur = sexp->value.as_child;
		while (cur != NULL)
		{
			next = cur->next;
			sconf_destroy(cur);
			cur = next;
		}
	}

	free(sexp);
}

/*
 * ---------------------------------------------------------------------------
 * dump
 * ---------------------------------------------------------------------------
 */

static const struct {
	const char *name;
	char value;
} special_char_table[] = {
	{ "newline", '\n' },
	{ "alarm", '\a' },
	{ "backspace", '\b' },
	{ "space", ' ' },
	{ "null", '\0' },
	{ "return", '\r' },
	{ "tab", '\t' },
	{ NULL, '\0' }
};

static char
get_decimal_point(void)
{
#ifdef HAVE_LOCALECONV
	return (localeconv()->decimal_point[0]);
#endif /* HAVE_LOCALECONV */
	return ('.');
}

static void
dump_string(FILE *fp, const char *str)
{
	fputc('"', fp);
	for (; *str != '\0'; str++)
	{
		switch (*str)
		{
		case '\n':
			fputs("\\n", fp);
			break;
		case '\a':
			fputs("\\a", fp);
			break;
		case '\b':
			fputs("\\b", fp);
			break;
		case '\r':
			fputs("\\r", fp);
			break;
		case '\t':
			fputs("\\t", fp);
			break;
		case '"':
			fputs("\\\"", fp);
			break;
		case '\\':
			fputs("\\\\", fp);
			break;
		default:
			fputc(*str, fp);
			break;
		}
	}
	fputc('"', fp);
}

static void
dump_char(FILE *fp, char c)
{
	size_t idx;

	for (idx = 0; special_char_table[idx].name != NULL; idx++)
	{
		if (c == special_char_table[idx].value)
		{
			fprintf(fp, "\\%s", special_char_table[idx].name);
			return;
		}
	}
	fprintf(fp, "\\%c", c);
}

static void
dump_double(FILE *fp, double d)
{
	char buf[64];
	char *ptr;

	snprintf(buf, 64, "%.17g", d);

	ptr = strchr(buf, get_decimal_point());
	if (ptr != NULL)
	{
		*ptr = '.';
	}

	fputs(buf, fp);

	if (buf[strspn(buf, "-0123456789")] == '\0')
	{
		fputs(".0", fp);
	}
}

static void
dump_level(FILE *fp, const struct sconf *sexp, int level)
{
	struct sconf *child;

	if (fp == NULL || sexp == NULL) return;

	switch (sexp->type)
	{
	case SCONF_T_SYMBOL:
		fprintf(fp, "%s", sexp->value.as_string);
		break;
	case SCONF_T_STRING:
		dump_string(fp, sexp->value.as_string);
		break;
	case SCONF_T_INT:
		fprintf(fp, "%d", sexp->value.as_int);
		break;
	case SCONF_T_DOUBLE:
		dump_double(fp, sexp->value.as_double);
		break;
	case SCONF_T_NIL:
		fprintf(fp, "nil");
		break;
	case SCONF_T_BOOL:
		if (sexp->value.as_int == SCONF_TRUE)
		{
			fprintf(fp, "true");
		}
		else
		{
			fprintf(fp, "false");
		}
		break;
	case SCONF_T_CHAR:
		dump_char(fp, (char)sexp->value.as_int);
		break;
	case SCONF_T_LIST: /* XXX: rework indentation */
		if (level > 1)
		{
			fprintf(fp, "\n");
		}
		fprintf(fp, "%*s", level, "(");
		for (child = sexp->value.as_child;
			 child != NULL;
			 child = child->next)
		{
			dump_level(fp, child, level+1);
			if (child->next != NULL)
			{
				fprintf(fp, " ");
			}
		}
		fprintf(fp, ")");
		break;
	}
}

void
sconf_dump(FILE *fp, const struct sconf *sexp)
{
	dump_level(fp, sexp, 1);
}

/*
 * ---------------------------------------------------------------------------
 * parser
 * ---------------------------------------------------------------------------
 */

struct cstr {
	size_t cap;
	size_t cnt;
	char *s;
};

struct parser {
	const char *data;
	size_t len;
	size_t off;
	int depth;
	struct cstr buff;
};

#define CSTR_BASE_CAP 8

static inline void
cstr_init(struct cstr *cs)
{
	cs->cap = 0;
	cs->cnt = 0;
	cs->s = NULL;
}

static inline void
cstr_destroy(struct cstr *cs)
{
	cs->cap = 0;
	cs->cnt = 0;
	free(cs->s);
	cs->s = NULL;
}

static inline void
cstr_reset(struct cstr *cs)
{
	cs->cnt = 0;
}

static int
cstr_append(struct cstr *cs, char c)
{
	size_t cap;
	char *s;

	if (cs->cnt >= cs->cap)
	{
		cap = cs->cap >= CSTR_BASE_CAP ? cs->cap * 2 : CSTR_BASE_CAP;
		s = (char *)realloc(cs->s, cap * sizeof(char));
		if (s == NULL)
		{
			sconf_last_error = SCONF_ERR_MALLOC;
			return (SCONF_FALSE);
		}
		cs->s = s;
		cs->cap = cap;
	}
	cs->s[cs->cnt++] = c;

	return (SCONF_TRUE);
}

static int parse_value(struct sconf *itm, struct parser *p);

static inline int
parse_peek(const struct parser *p)
{
	int c;

	if (p->off >= p->len) return (EOF);

	c = (unsigned char)p->data[p->off];
	if (c == '\0') return (EOF);

	return (c);
}

static inline int
parse_next(struct parser *p)
{
	int c;

	c = parse_peek(p);
	if (c == EOF) return (EOF);

	p->off++;

	return (c);
}

static void
parse_comment(struct parser *p)
{
	int c;

	c = parse_next(p);
	while (c != EOF)
	{
		c = parse_next(p);
		if (c == '\n') return;
	}
}

static void
parse_skip(struct parser *p)
{
redo:
	while (isspace(parse_peek(p)))
	{
		p->off++;
	}

	if (parse_peek(p) == ';')
	{
		parse_comment(p);
		goto redo;
	}
}

static int
parse_is_delimiter(int c)
{
	return (c == EOF || isspace(c) || c == '(' || c == ')'
			|| c == '"' || c == ';');
}

static int
parse_token(struct parser *p)
{
	cstr_reset(&p->buff);
	while (!parse_is_delimiter(parse_peek(p)))
	{
		if (cstr_append(&p->buff, parse_next(p)) == SCONF_FALSE)
		{
			return (SCONF_FALSE);
		}
	}

	return (cstr_append(&p->buff, '\0'));
}

static int
parse_set_text(struct sconf *itm, const char *str)
{
	char *ptr;

	ptr = strdup(str);
	if (ptr == NULL)
	{
		sconf_last_error = SCONF_ERR_MALLOC;
		return (SCONF_FALSE);
	}

	itm->value.as_string = ptr;
	return (SCONF_TRUE);
}

static int
parse_list(struct sconf *itm, struct parser *p)
{
	int c;
	struct sconf *tmp;

	itm->type = SCONF_T_LIST;
	itm->value.as_child = NULL;

	if (p->depth >= SCONF_MAX_DEPTH)
	{
		sconf_last_error = SCONF_ERR_DEPTH;
		return (SCONF_FALSE);
	}

	p->depth++;

	while (1)
	{
		parse_skip(p);
		c = parse_peek(p);
		if (c == ')')
		{
			p->off++;
			p->depth--;
			return (SCONF_TRUE);
		}
		else if (c == EOF)
		{
			sconf_last_error = SCONF_ERR_EOF;
			return (SCONF_FALSE);
		}

		tmp = sconf_new();
		if (tmp == NULL) return (SCONF_FALSE);
		if (parse_value(tmp, p) != SCONF_TRUE)
		{
			sconf_destroy(tmp);
			return (SCONF_FALSE);
		}

		sconf_list_append(itm, tmp);
	}

	return (SCONF_FALSE);
}

static int
parse_maybe_number(const char *s)
{
	if (*s == '-') s++;
	if (*s == '.') s++;

	return (isdigit(*s));
}

static int
parse_double(const char *s, double *out)
{
	char *endptr;
	char dot;
	char *copy;
	char *tmp;
	int ret;

	copy = strdup(s);
	if (copy == NULL)
	{
		sconf_last_error = SCONF_ERR_MALLOC;
		return (SCONF_FALSE);
	}

	tmp = strchr(copy, '.');
	if (tmp != NULL)
	{
		*tmp = get_decimal_point();
	}

	ret = SCONF_FALSE;
	errno = 0;
	*out = strtod(copy, &endptr);
	if (*endptr == '\0')
	{
		ret = SCONF_TRUE;
	}

	free(copy);
	return (ret);
}

static int
sym_valid(const char *sym)
{
	size_t idx;
	char *endptr;
	double d;

	if (sym == NULL) return (SCONF_FALSE);
	if (*sym == '\0' || *sym == '\\') return (SCONF_FALSE);

	if (strcmp(sym, "yes") == 0
		|| strcmp(sym, "true") == 0
		|| strcmp(sym, "no") == 0
		|| strcmp(sym, "false") == 0
		|| strcmp(sym, "nil") == 0)
	{
		return (SCONF_FALSE);
	}

	for (idx = 0; sym[idx] != '\0'; idx++)
	{
		if (parse_is_delimiter(sym[idx]))
		{
			return (SCONF_FALSE);
		}
	}

	if (parse_maybe_number(sym))
	{
		strtol(sym, &endptr, 0);
		if (*endptr == '\0') return (SCONF_FALSE);
		if (parse_double(sym, &d) == SCONF_TRUE)
		{
			return (SCONF_FALSE);
		}
	}

	return (SCONF_TRUE);
}

static int
parse_atom(struct sconf *itm, struct parser *p)
{
	const char *str;
	long l;
	double d;
	char *endptr;

	if (parse_token(p) == SCONF_FALSE)
	{
		return (SCONF_FALSE);
	}

	str = p->buff.s;

	if (strcmp(str, "nil") == 0)
	{
		itm->type = SCONF_T_NIL;
		return (SCONF_TRUE);
	}
	if (strcmp(str, "yes") == 0 || strcmp(str, "true") == 0)
	{
		itm->type = SCONF_T_BOOL;
		itm->value.as_int = SCONF_TRUE;
		return (SCONF_TRUE);
	}
	if (strcmp(str, "no") == 0 || strcmp(str, "false") == 0)
	{
		itm->type = SCONF_T_BOOL;
		itm->value.as_int = SCONF_FALSE;
		return (SCONF_TRUE);
	}

	if (parse_maybe_number(str))
	{
		errno = 0;
		l = strtol(str, &endptr, 0);
		if (*endptr == '\0')
		{
			if (errno == ERANGE || l < INT_MIN || l > INT_MAX)
			{
				goto err_range;
			}
			itm->type = SCONF_T_INT;
			itm->value.as_int = (int)l;
			return (SCONF_TRUE);
		}

		if (parse_double(str, &d) == SCONF_TRUE)
		{
			if (errno == ERANGE && (d > 1.0 || d < -1.0))
			{
				goto err_range;
			}
			itm->type = SCONF_T_DOUBLE;
			itm->value.as_double = d;
			return (SCONF_TRUE);
		}
	}

	itm->type = SCONF_T_SYMBOL;
	return (parse_set_text(itm, str));

err_range:
	sconf_last_error = SCONF_ERR_RANGE;
	return (SCONF_FALSE);
}

static int
parse_char(struct sconf *itm, struct parser *p)
{
	int c;
	size_t idx;

	cstr_reset(&p->buff);

	c = parse_next(p);
	if (c == EOF)
	{
		sconf_last_error = SCONF_ERR_EOF;
		return (SCONF_FALSE);
	}

	if (cstr_append(&p->buff, c) == SCONF_FALSE)
	{
		return (SCONF_FALSE);
	}

	while (isalpha(c) && isalpha(parse_peek(p)))
	{
		c = parse_next(p);
		if (cstr_append(&p->buff, c) == SCONF_FALSE)
		{
			return (SCONF_FALSE);
		}
	}

	if (cstr_append(&p->buff, '\0') == SCONF_FALSE)
	{
		return (SCONF_FALSE);
	}


	itm->type = SCONF_T_CHAR;
	if (p->buff.cnt == 2) /* '<char>\0' */
	{
		itm->value.as_int = p->buff.s[0];
		return (SCONF_TRUE);
	}

	for (idx = 0; special_char_table[idx].name != NULL; idx++)
	{
		if (strcmp(p->buff.s, special_char_table[idx].name) == 0)
		{
			itm->value.as_int = special_char_table[idx].value;
			return (SCONF_TRUE);
		}
	}

	sconf_last_error = SCONF_ERR_SYNTAX;
	return (SCONF_FALSE);
}

static int
parse_string(struct sconf *itm, struct parser *p)
{
	int c;

	cstr_reset(&p->buff);
	while ((c = parse_next(p)) != EOF)
	{
		if (c == '"')
		{
			if (cstr_append(&p->buff, '\0') == SCONF_FALSE)
			{
				return (SCONF_FALSE);
			}
			itm->type = SCONF_T_STRING;
			return (parse_set_text(itm, p->buff.s));
		}

		if (c == '\\')
		{
			c = parse_next(p);
			if (c == EOF) break;

			switch (c)
			{
			case 'n':
				c = '\n';
				break;
			case 'a':
				c = '\a';
				break;
			case 'b':
				c = '\b';
				break;
			case 'r':
				c = '\r';
				break;
			case 't':
				c = '\t';
				break;
			case '"':
				break;
			default:
				if (cstr_append(&p->buff, '\\') == SCONF_FALSE)
				{
					return (SCONF_FALSE);
				}
				break;
			}
		}

		if (cstr_append(&p->buff, c) == SCONF_FALSE)
		{
			return (SCONF_FALSE);
		}
	}

	/* unexpected eof */
	sconf_last_error = SCONF_ERR_EOF;
	return (SCONF_FALSE);
}

static int
parse_value(struct sconf *itm, struct parser *p)
{
	int c;

	if (itm == NULL) return (SCONF_FALSE);

	parse_skip(p);

	c = parse_peek(p);
	switch (c)
	{
	case EOF:
		sconf_last_error = SCONF_ERR_EOF;
		return (SCONF_FALSE);
		break;
	case '(':
		p->off++;
		return (parse_list(itm, p));
		break;
	case ')':
		sconf_last_error = SCONF_ERR_SYNTAX;
		return (SCONF_FALSE);
		break;
	case '\\':
		p->off++;
		return (parse_char(itm, p));
		break; /* char */
	case '"':
		p->off++;
		return (parse_string(itm, p));
		break; /* string */
	default:
		return (parse_atom(itm, p));
		break;
	}

	return (SCONF_FALSE);
}

struct sconf *
sconf_parse_with_len(const char *str, size_t len)
{
	struct parser p;
	struct sconf *sexp;
	struct sconf *list;

	sconf_last_error = SCONF_OK; /* reset error */

	if (str == NULL || len == 0)
	{
		sconf_last_error = SCONF_ERR_EOF;
		return (NULL);
	}

	p.data = str;
	p.len = len;
	p.off = 0;
	p.depth = 0;
	cstr_init(&p.buff);

	sexp = sconf_new();
	if (sexp == NULL) return (NULL);

	if (parse_value(sexp, &p) == SCONF_FALSE)
	{
		cstr_destroy(&p.buff);
		sconf_destroy(sexp);
		return (NULL);
	}

	list = sexp;

	parse_skip(&p);
	if (parse_peek(&p) == EOF)
	{
		goto end;
	}

	list = sconf_new_list();
	if (list == NULL)
	{
		sconf_destroy(sexp);
		goto end;
	}

	sconf_list_append(list, sexp);
	while (parse_peek(&p) != EOF)
	{
		sexp = sconf_new();
		if (parse_value(sexp, &p) == SCONF_FALSE)
		{
			sconf_destroy(sexp);
			sconf_destroy(list);
			list = NULL;
			goto end;
		}

		sconf_list_append(list, sexp);

		parse_skip(&p);
	}

end:
	cstr_destroy(&p.buff);
	return (list);
}

struct sconf *
sconf_parse(const char *str)
{
	if (str == NULL || *str == '\0')
	{
		sconf_last_error = SCONF_ERR_EOF;
		return (NULL);
	}

	return (sconf_parse_with_len(str, strlen(str)));
}

struct sconf *
sconf_load(FILE *fp)
{
	long fsz;
	char *content;
	struct sconf *sexp;

	sconf_last_error = SCONF_OK;

	if (fp == NULL) goto err_io;

	if (fseek(fp, 0, SEEK_END) != 0)
	{
		goto err_io;
	}

	fsz = ftell(fp);
	if (fsz < 0) goto err_io;
	if (fsz == 0)
	{
		sconf_last_error = SCONF_ERR_EOF;
		return (NULL);
	}

	rewind(fp);

	content = (char *)malloc(fsz + sizeof(char));
	if (content == NULL)
	{
		sconf_last_error = SCONF_ERR_MALLOC;
		return (NULL);
	}

	if (fread(content, fsz, 1, fp) != 1)
	{
		free(content);
		goto err_io;
	}

	content[fsz] = '\0';

	sexp = sconf_parse_with_len(content, fsz + 1);
	free(content);

	return (sexp);

err_io:
	sconf_last_error = SCONF_ERR_IO;
	return (NULL);
}
