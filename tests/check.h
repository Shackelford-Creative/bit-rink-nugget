/* SPDX-License-Identifier: GPL-2.0-only */
/* check.h: what every test file here counts with */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails, checks;
static const char *group;

#define CHECK(x, ...) do { checks++; if (!(x)) { if (++fails <= 12) \
	printf("FAIL %s:%d (%s) %s: ", __FILE__, __LINE__, group, #x), printf(__VA_ARGS__), puts(""); } } while (0)

static int checked(const char *what)
{
	printf("%s: %d checks, %d failed\n", what, checks, fails);
	return fails != 0;
}
