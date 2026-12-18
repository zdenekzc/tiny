#!/usr/bin/env python3
"""Patches for the TinyCC x86-64 userland build of ToaruOS 2.3.2.

Run after patch-kernel.py on a disposable copy of _import/download/toaruos-src.
The replacements are exact and fail loudly on an unexpected source version.
"""
import os
import sys

SRC = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "_build/toaru-userland-tcc/src")


def path(rel):
    return os.path.join(SRC, rel)


def patch(rel, old, new, count=1):
    p = path(rel)
    with open(p, encoding="utf-8", errors="replace") as f:
        text = f.read()
    found = text.count(old)
    if found < count:
        sys.exit("patch-userland.py: %s: pattern not found (%d of %d)" % (rel, found, count))
    with open(p, "w", encoding="utf-8") as f:
        f.write(text.replace(old, new, count))
    print("  %-38s %d x" % (rel, count))


if not os.path.isfile(path("libc/main.c")):
    sys.exit("patch-userland.py: no ToaruOS sources in %s" % SRC)
with open(path("libc/arch/x86_64/math.c"), encoding="utf-8") as f:
    if "__tcc_x87_round" in f.read():
        sys.exit("patch-userland.py: %s is already patched" % SRC)
with open(path("kernel/arch/x86_64/main.c"), encoding="utf-8", errors="replace") as f:
    if "__arch_rdmsr" not in f.read():
        sys.exit("patch-userland.py: run patch-kernel.py first")

# Existing NO_SSE implementations are portable and avoid GCC's xmmintrin.h.
for rel in ("lib/graphics.c", "lib/jpeg.c"):
    patch(rel, "#include <xmmintrin.h>",
          "#if !defined(NO_SSE) && defined(__x86_64__)\n#include <xmmintrin.h>\n#endif")

# TinyCC has no GCC nested functions. The comparators capture nothing, so make
# them ordinary file-static functions.
patch("apps/file-browser.c", "static void load_directory(const char * path, int modifies_history) {",
"""static int file_comparator(const void * c1, const void * c2) {
	const struct File * f1 = *(const struct File **)(c1);
	const struct File * f2 = *(const struct File **)(c2);
	/* Launchers before directories before files */
	if (f1->type > f2->type) return -1;
	if (f2->type > f1->type) return 1;
	/* Launchers sorted by filename, not by display name */
	if (f1->type == 2 && f2->type == 2) {
		return strcmp(f1->filename, f2->filename);
	}
	/* Files sorted by name */
	return strcmp(f1->name, f2->name);
}

static void load_directory(const char * path, int modifies_history) {""")
patch("apps/file-browser.c", """	int comparator(const void * c1, const void * c2) {
		const struct File * f1 = *(const struct File **)(c1);
		const struct File * f2 = *(const struct File **)(c2);
		/* Launchers before directories before files */
		if (f1->type > f2->type) return -1;
		if (f2->type > f1->type) return 1;
		/* Launchers sorted by filename, not by display name */
		if (f1->type == 2 && f2->type == 2) {
			return strcmp(f1->filename, f2->filename);
		}
		/* Files sorted by name */
		return strcmp(f1->name, f2->name);
	}
	qsort(file_pointers, file_pointers_len, sizeof(struct File *), comparator);""",
"	qsort(file_pointers, file_pointers_len, sizeof(struct File *), file_comparator);")

patch("apps/package-manager.c", "static void load_manifest(void) {",
"""static int package_comparator(const void * c1, const void * c2) {
	const struct Package * f1 = *(const struct Package **)(c1);
	const struct Package * f2 = *(const struct Package **)(c2);
	return strcmp(f1->name, f2->name);
}

static void load_manifest(void) {""")
patch("apps/package-manager.c", """		int comparator(const void * c1, const void * c2) {
			const struct Package * f1 = *(const struct Package **)(c1);
			const struct Package * f2 = *(const struct Package **)(c2);
			return strcmp(f1->name, f2->name);
		}
		qsort(pkg_pointers, pkg_pointers_len, sizeof(struct Package *), comparator);""",
"		qsort(pkg_pointers, pkg_pointers_len, sizeof(struct Package *), package_comparator);")

# TinyCC 0.9.28 takes the address of a VLA incorrectly: &commands produces the
# address of its local pointer slot, not the array storage. The VLA itself decays
# correctly, and the comparator uses only strcmp (not addresses of elements).
patch("apps/esh.c",
      "qsort(&commands, shell_commands_len, sizeof(struct command), comp_shell_commands);",
      "qsort(commands, shell_commands_len, sizeof(struct command), comp_shell_commands);")

# TinyCC 0.9.28 leaves __builtin_mul_overflow as an unresolved external. cmp
# uses it for size_t, for which a division check is direct and portable.
patch("apps/cmp.c", """		if (__builtin_mul_overflow(out, amount, &out)) {
			fprintf(stderr, "%s: '%s' is too big\\n", argv[0], c);
			return 1;
		}""",
"""		if (amount && out > SIZE_MAX / amount) {
			fprintf(stderr, "%s: '%s' is too big\\n", argv[0], c);
			return 1;
		}
		out *= amount;""")

# The x87 register constraints of GCC are replaced by tiny ABI wrappers; the
# instructions themselves remain in libc-rt-x86_64.S, assembled by GNU as.
with open(path("libc/arch/x86_64/math.c"), "w", encoding="utf-8") as f:
    f.write("""#include <math.h>

extern double __tcc_x87_round(double);
extern double __tcc_x87_pow(double, double);
extern double __tcc_x87_fmod(double, double);
extern double __tcc_x87_tan(double);
extern double __tcc_x87_atan2(double, double);
extern double __tcc_sse_sqrt(double);

double floor(double x) {
	if (x == 0.0) return x;
	double out = __tcc_x87_round(x);
	if (out > x) return out - 1.0;
	return out;
}

double pow(double x, double y) { return __tcc_x87_pow(x, y); }
double fmod(double x, double y) { return __tcc_x87_fmod(x, y); }
double tan(double x) { return __tcc_x87_tan(x); }
double atan2(double y, double x) { return __tcc_x87_atan2(y, x); }
double sqrt(double x) { return __tcc_sse_sqrt(x); }
""")
print("  %-38s TinyCC wrappers" % "libc/arch/x86_64/math.c")
with open(path("libc/arch/x86_64/setjmp.c"), "w", encoding="utf-8") as f:
    f.write("/* TinyCC build: setjmp and longjmp are in toaruos-tcc/libc-rt-x86_64.S. */\n")
print("  %-38s external assembly" % "libc/arch/x86_64/setjmp.c")

# TinyCC 0.9.28 has no __VA_OPT__. Two printf calls are equivalent here and
# also work when the format has no additional arguments.
patch("modules/ext2.c",
      '#define debug_print(lvl, str, ...) do { if (this->flags & EXT2_FLAG_LOUD) { printf("ext2: %s: " str "\\n", #lvl __VA_OPT__(,) __VA_ARGS__); } } while (0)',
      '#define debug_print(lvl, ...) do { if (this->flags & EXT2_FLAG_LOUD) { printf("ext2: %s: ", #lvl); printf(__VA_ARGS__); printf("\\n"); } } while (0)')

# The modules run in the kernel, which exports __arch_bar from its runtime.
patch("modules/e1000.c", "#include <net/if.h>",
      "#include <net/if.h>\n\nextern void __arch_bar(void); /* TinyCC has no __sync_synchronize builtin. */")
patch("modules/e1000.c", "__sync_synchronize();", "__arch_bar();", 3)

print("patch-userland.py: done")
