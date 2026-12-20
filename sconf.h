/*
 * Copyright (C) 2025 d0p1.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

/**
 * \file sconf.h
 * \brief Lightweight S-expression library for confinguration files.
 *
 * libsconf provides a simple interface to parse, inspect, create and
 * manipulate S-expressions.
 */
#ifndef SCONF_H
# define SCONF_H 1

# include <stdlib.h>
# include <stdarg.h>
# include <stdio.h>
# include <stdint.h>

# ifdef __cplusplus
extern "C"
{
# endif /* __cplusplus */

/**
 * \brief Marks termination in variadic list append calls.
 */
# define SCONF_END ((struct sconf *)0)

/**
 * \enum sconf_error
 * \brief Error codes returned by sconf_get_last_error().
 */
enum sconf_error {
	SCONF_OK = 0,          /**< No error */
	SCONF_ERR_MALLOC,      /**< Memory allocation failed */
	SCONF_ERR_OUTOFBOUND,  /**< Index out of range */
	SCONF_ERR_NOTALIST,    /**< Object is not a list */
	SCONF_ERR_EOF,         /**< Unexpected EOF during parsing */
	SCONF_ERR_SYNTAX,      /**< Syntax error during parsing */
	SCONF_ERR_RANGE,       /**< Number out of range */
	SCONF_ERR_DEPTH,       /**< Too many nested lists */
	SCONF_ERR_IO,          /**< I/O error */
	SCONF_ERR_NOTFOUND,    /**< Key not found, or key without value */
	SCONF_ERR_TYPE,        /**< Value is not of the requested type */
};

/**
 * \enum sconf_bool
 * \brief Boolean values.
 */
enum sconf_bool {
	SCONF_FALSE = 0,
	SCONF_TRUE  = 1,
};

/**
 * \enum sconf_type
 * \brief Type of an S-expression object.
 */
enum sconf_type {
	SCONF_T_NIL,    /**< Empty value (`nil`) */
	SCONF_T_LIST,   /**< List of S-expression */
	SCONF_T_STRING, /**< Null-terminated string (`"text"`) */
	SCONF_T_CHAR,   /**< Single character (`\a`) */
	SCONF_T_INT,    /**< Integer number */
	SCONF_T_DOUBLE, /**< Floating-point number */
	SCONF_T_SYMBOL, /**< Symbol identifier (`BareWord`) */
	SCONF_T_BOOL    /**< Boolean (`true`, `yes`, `false`, `no`) */
};

/**
 * \struct sconf
 * \brief Represents a single S-expression object.
 */
struct sconf {
	enum sconf_type type; /**< object type */

	struct sconf *next;   /**< next element in list */
	struct sconf *prev;   /**< previous element in list */

	union {
		char *as_string;        /**< For strings and symbols */
		int as_int;             /**< For integers, characters and booleans */
		double as_double;       /**< For floating-point numbers */
		struct sconf *as_child; /**< For list first elements */
	} value;             /**<  object value, depends on \c type */
};

/**
 * \brief Get library version as a constant string (eg: 1.0.0).
 * \return Null-terminated version string.
 */
const char *sconf_version(void);

/**
 * \brief Parse S-expression from an open FILE stream.
 * \param fp input file pointer
 * \return Parsed object or NULL on error.
 */
struct sconf *sconf_load(FILE *fp);

/**
 * \brief Parse S-expression from a null-terminated string.
 * \param str input null-terminated string
 * \return Parsed object or NULL on error.
 */
struct sconf *sconf_parse(const char *str);

/**
 * \brief Parse S-expression from buffer with length.
 * \param str input buffer
 * \param len buffer length
 * \return Parsed object or NULL on error.
 */
struct sconf *sconf_parse_with_len(const char *str, size_t len);

/**
 * \brief Pretty-print an S-expression to a stream.
 * \param fp output stream
 * \param sexp S-expression.
 */
void sconf_dump(FILE *fp, const struct sconf *sexp);

struct sconf *sconf_new_nil(void);
struct sconf *sconf_new_list(void);

struct sconf *sconf_new_list_with(struct sconf *itm, ...);

/**
 * \brief Create a symbol
 * \param sym symbol name
 * \return The symbol, or NULL.
 */
struct sconf *sconf_new_symbol(const char *sym);
struct sconf *sconf_new_string(const char *str);
struct sconf *sconf_new_char(char c);
struct sconf *sconf_new_int(int i);
struct sconf *sconf_new_double(double d);
struct sconf *sconf_new_bool(enum sconf_bool b);
struct sconf *sconf_new_true(void);
struct sconf *sconf_new_false(void);

/**
 * \brief Deep clone an S-expresssion
 * \param sexp object to clone
 * \return New object or NULL on error.
 */
struct sconf *sconf_clone(const struct sconf *sexp);

int sconf_equal(const struct sconf *s1, const struct sconf *s2);

/**
 * \brief Prepend an object to a list.
 * \param lst list root
 * \param itm element to add
 * \return SCONF_TRUE on success, SCONF_FALSE otherwise.
 */
int sconf_list_prepend(struct sconf *lst, struct sconf *itm);

/**
 * \brief Append an object to a list.
 * \param lst list root
 * \param itm element to add
 * \return SCONF_TRUE on success, SCONF_FALSE on error otherwise.
 */
int sconf_list_append(struct sconf *lst, struct sconf *itm);

/**
 * \brief Append multiple objects to a list.
 * \param lst list root
 * \param ... elements to add, ending with SCONF_END
 * \return SCONF_TRUE on success, SCONF_FALSE on error otherwise.
 */
int sconf_list_appends(struct sconf *lst, ...);

/**
 * \brief Remove an element from a list (not destroyed).
 * \param lst list root
 * \param itm element to remove
 * \return SCONF_TRUE on success, SCONF_FALSE on error otherwise.
 */
int sconf_list_remove(struct sconf *lst, struct sconf *itm);

/**
 * \brief Remove an element from a list and destroy it.
 * \param lst list root
 * \param itm element to delete
 * \return SCONF_TRUE on success, SCONF_FALSE on error otherwise.
 */
int sconf_list_delete(struct sconf *lst, struct sconf *itm);

/**
 * \brief Check if an element belongs to a list.
 * 
 * Only the direct elements of \p lst are considered, not those of its
 * sub-lists.
 *
 * \param lst list root
 * \param itm element to look for
 * \return SCONF_TRUE if \p itm is an element of \p lst, SCONF_FALSE
 * otherwise (SCONF_ERR_NOTALIT is set if \p lst is not a list).
 */
int sconf_list_contains(struct sconf *lst, const struct sconf *itm);

/**
 * \brief Replace an element of a list.
 * \param lst list root
 * \param olditm element to replace
 * \param newitm substitute
 * \return SCONF_TRUE on success, SCONF_FALSE otherwise.
 */
int sconf_list_replace(struct sconf *lst, const struct sconf *olditm, struct sconf *newitm);

/**
 * \brief Count list elements.
 * \param lst list root
 * \return number of elements.
 */
int sconf_list_size(const struct sconf *lst);

/**
 * \brief Retrive element at index.
 * \param lst list root
 * \param idx index
 * \return Object or NULL if out of range.
 */
struct sconf *sconf_list_at(const struct sconf *lst, int idx);

/**
 * \brief Return the first element of a list.
 * \param lst list root
 * \return Object or NULL on empty list.
 */
struct sconf *sconf_list_first(const struct sconf *lst);

/**
 * \brief Return the last element of a list.
 * \param lst list root
 * \return Object or NULL on empty list.
 */
struct sconf *sconf_list_last(const struct sconf *lst);

/**
 * \brief Check if list is empty.
 * \param lst list root
 * \return SCONF_TRUE if empty, SCONF_FALSE otherwise.
 */
int sconf_list_is_empty(const struct sconf *lst);

/**
 * \brief Get the entry associated with a key.
 *
 * Looks for the first sub-list whose head is the symbol \p key and returns
 * the whole sub-list.
 *
 * \param sexp list root
 * \param key key to search for
 * \return The sub-list, or NULL if the key is missing.
 */
struct sconf *sconf_find(const struct sconf *sexp, const char *key);

/**
 */
int scon_has(const struct sconf *sexp, const char *key);

/**
 * \brief Get the value associated with a key.
 *
 * Looks for the first sub-list whose head is the symbol \p key and returns
 * its second element.
 *
 * \param sexp list root
 * \param key key to search for
 * \return Object or NULL if the key is missing or has no value.
 * \note Only the first value is returned. Use sconf_find() for keys with
 * several values.
 */
struct sconf *sconf_get(const struct sconf *sexp, const char *key);

/**
 * \brief Integer value (SCONF_T_INT only).
*/
int sconf_get_int(const struct sconf *sexp, const char *key, int *out);

/**
 * \brief Floating-point value (SCONF_T_DOUBLE, or SCONF_INT converted).
 */
int sconf_get_double(const struct sconf *sexp, const char *key, double *out);

/**
 * \brief Boolean value as SCONF_TRUE or SCONF_FALSE.
 */
int sconf_get_bool(const struct sconf *sexp, const char *key, int *out);

/**
 * \brief Character value.
 */
int sconf_get_char(const struct sconf *sexp, const char *key, char *out);

/**
 * \brief String value (string or symbol, so both "fast" and fast work).
 * \note The result belongs to the S-expression, do not free it.
 */
int sconf_get_string(const struct sconf *sexp, const char *key, const char **out);

int sconf_set(struct sconf *sexp, const char *key, struct sconf *value);

/**
 * \brief Remove a key and its values.
 * \param sexp list root
 * \param key key to remove
 * \return SCONF_TRUE on success, SCONF_FALSE otherwise.
 */
int sconf_unset(struct sconf *sexp, const char *key);

/**
 * \brief Free an S-expression object and everything it holds.
 */
void sconf_destroy(struct sconf *sexp);

/**
 * \brief Get the last error code.
 */
enum sconf_error sconf_get_last_error(void);

/**
 * \brief Convert an error code to a readable string.
 */
const char *sconf_error_str(enum sconf_error err);

static inline int
sconf_is_bool(const struct sconf *sexp)
{
	return (sexp != NULL && sexp->type == SCONF_T_BOOL);
}

static inline int
sconf_is_true(const struct sconf *sexp)
{
	return (sconf_is_bool(sexp) && sexp->value.as_int == SCONF_TRUE);
}

static inline int
sconf_is_false(const struct sconf *sexp)
{
	return (!sconf_is_bool(sexp) /* if not bool default as false */
			|| sexp->value.as_int == SCONF_FALSE);
}

static inline int
sconf_is_nil(const struct sconf *sexp)
{
	return (sexp == NULL || sexp->type == SCONF_T_NIL);
}

static inline int
sconf_is_int(const struct sconf *sexp)
{
	return (sexp != NULL && sexp->type == SCONF_T_INT);
}

static inline int
sconf_is_char(const struct sconf *sexp)
{
	return (sexp != NULL && sexp->type == SCONF_T_CHAR);
}

static inline int
sconf_is_double(const struct sconf *sexp)
{
	return (sexp != NULL && sexp->type == SCONF_T_DOUBLE);
}

static inline int
sconf_is_string(const struct sconf *sexp)
{
	return (sexp != NULL && sexp->type == SCONF_T_STRING);
}

static inline int
sconf_is_symbol(const struct sconf *sexp)
{
	return (sexp != NULL && sexp->type == SCONF_T_SYMBOL);
}

static inline int
sconf_is_list(const struct sconf *sexp)
{
	return (sexp != NULL && sexp->type == SCONF_T_LIST);
}

static inline char *
sconf_as_string(const struct sconf *sexp)
{
	if (!sconf_is_string(sexp)) return (NULL);

	return (sexp->value.as_string);
}

static inline char *
sconf_as_symbol_string(const struct sconf *sexp)
{
	if (!sconf_is_symbol(sexp)) return (NULL);

	return (sexp->value.as_string);
}

static inline int
sconf_as_int(const struct sconf *sexp, int *out)
{
	if (!sconf_is_int(sexp)) return (SCONF_FALSE);
	if (out != NULL) *out = sexp->value.as_int;

	return (SCONF_TRUE);
}

static inline int
sconf_as_double(const struct sconf *sexp, double *out)
{
	if (sconf_is_int(sexp))
	{
		if (out != NULL) *out = (double)sexp->value.as_int;
		return (SCONF_TRUE);
	}
	if (!sconf_is_double(sexp)) return (SCONF_FALSE);
	if (out != NULL) *out = sexp->value.as_double;

	return (SCONF_TRUE);
}

static inline int
sconf_as_bool(const struct sconf *sexp, int *out)
{
	if (!sconf_is_bool(sexp)) return (SCONF_FALSE);
	if (out != NULL)
	{
		*out = (sexp->value.as_int == SCONF_TRUE);
	}

	return (SCONF_TRUE);
}

static inline int
sconf_as_char(const struct sconf *sexp, char *out)
{
	if (!sconf_is_char(sexp)) return (SCONF_FALSE);
	if (out != NULL)
	{
		*out = (char)sexp->value.as_int;
	}

	return (SCONF_TRUE);
}

# ifdef __cplusplus
}
# endif /* __cplusplus */

#endif /* !SCONF_H */
