#!/usr/bin/env python3
"""Patches for the TinyCC ARM64 userland build of ToaruOS 2.3.2.

Run after patch-kernel-arm64.py on a disposable copy of the ToaruOS sources.
The replacements are exact and fail loudly on an unexpected source version.
"""
import os
import sys

SRC = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else "_build/toaru-userland-arm64/src")


def path(rel):
    return os.path.join(SRC, rel)


def patch(rel, old, new, count=1):
    p = path(rel)
    with open(p, encoding="utf-8", errors="replace") as f:
        text = f.read()
    found = text.count(old)
    if found < count:
        sys.exit("patch-userland-arm64.py: %s: pattern not found (%d of %d)" % (rel, found, count))
    with open(p, "w", encoding="utf-8") as f:
        f.write(text.replace(old, new, count))
    print("  %-38s %d x" % (rel, count))


if not os.path.isfile(path("libc/main.c")):
    sys.exit("patch-userland-arm64.py: no ToaruOS sources in %s" % SRC)
with open(path("libc/arch/aarch64/bad.c"), encoding="utf-8") as f:
    if "__tcc_a64_sqrt" in f.read():
        sys.exit("patch-userland-arm64.py: %s is already patched" % SRC)
with open(path("base/usr/include/kernel/process.h"), encoding="utf-8", errors="replace") as f:
    if "__arch_get_tpidr_el1" not in f.read():
        sys.exit("patch-userland-arm64.py: run patch-kernel-arm64.py first")

# Existing NO_SSE implementations are portable and avoid GCC's xmmintrin.h.
for rel in ("lib/graphics.c", "lib/jpeg.c"):
    patch(rel, "#include <xmmintrin.h>",
          "#if !defined(NO_SSE) && defined(__x86_64__)\n#include <xmmintrin.h>\n#endif")

# Static archives can place the icon-cache and menu constructors before libc's
# own constructor. They use stdio immediately, so initialize libc explicitly
# before walking .ctors, and skip its second invocation at its original slot.
patch("libc/main.c", """		if (!__libc_init_called) {
			extern uintptr_t __init_array_start __attribute__((weak));
			extern uintptr_t __init_array_end __attribute__((weak));
			for (uintptr_t * constructor = &__init_array_start; constructor < &__init_array_end; ++constructor) {
				void (*constr)(void) = (void*)*constructor;
				constr();
			}
		}""",
"""		if (!__libc_init_called) {
			_libc_init();
			extern uintptr_t __init_array_start __attribute__((weak));
			extern uintptr_t __init_array_end __attribute__((weak));
			for (uintptr_t * constructor = &__init_array_start; constructor < &__init_array_end; ++constructor) {
				void (*constr)(void) = (void*)*constructor;
				if (constr != _libc_init) constr();
			}
		}""")

# These applications are statically linked, so dlopen cannot supply the JPEG
# and PNG decoders. Register the copies already linked into libtoaru.a directly.
patch("lib/graphics.c", """int load_sprite_tga(sprite_t *, FILE*);
int check_sprite_tga(FILE*);

static void _load_format_libraries() {

	/* Load the integrated ones so they are checked last */
	add_lib("tga", load_sprite_tga, check_sprite_tga);
	add_lib("bmp", load_sprite_bmp, check_sprite_bmp);
""",
"""int load_sprite_tga(sprite_t *, FILE*);
int check_sprite_tga(FILE*);
int load_sprite_png(sprite_t *, FILE*);
int check_sprite_png(FILE*);
int load_sprite_jpeg(sprite_t *, FILE*);
int check_sprite_jpeg(FILE*);

static void _load_format_libraries() {

	/* Load the integrated ones so they are checked last */
	add_lib("tga", load_sprite_tga, check_sprite_tga);
	add_lib("bmp", load_sprite_bmp, check_sprite_bmp);
	/* Static builds carry the image decoders in the same executable. */
	add_lib("jpeg", load_sprite_jpeg, check_sprite_jpeg);
	add_lib("png", load_sprite_png, check_sprite_png);
""")

# These two allocation macros use a VLA. As with esh's commands array, TinyCC
# takes &VLA as the address of a local pointer slot rather than the array data.
# Array decay produces the correct message address for both clients and the
# compositor (including advertisement replies and their sentinel).
patch("base/usr/include/toaru/yutani-internal.h",
      "#define yutani_msg_buildx_window_advertise_alloc(out, length) char _yutani_tmp_ ## LINE [sizeof(struct yutani_message) + sizeof(struct yutani_msg_window_advertise) + length]; yutani_msg_t * out = (void *)&_yutani_tmp_ ## LINE;",
      "#define yutani_msg_buildx_window_advertise_alloc(out, length) char _yutani_tmp_ ## LINE [sizeof(struct yutani_message) + sizeof(struct yutani_msg_window_advertise) + length]; yutani_msg_t * out = (void *)_yutani_tmp_ ## LINE;")
patch("base/usr/include/toaru/yutani-internal.h",
      "#define yutani_msg_buildx_clipboard_alloc(out, length) char _yutani_tmp_ ## LINE [sizeof(struct yutani_message) + sizeof(struct yutani_msg_clipboard)+length]; yutani_msg_t * out = (void *)&_yutani_tmp_ ## LINE;",
      "#define yutani_msg_buildx_clipboard_alloc(out, length) char _yutani_tmp_ ## LINE [sizeof(struct yutani_message) + sizeof(struct yutani_msg_clipboard)+length]; yutani_msg_t * out = (void *)_yutani_tmp_ ## LINE;")

# The panel widgets and the default fancy decoration theme are also already in
# libtoaru.a. Static executables can not load their .so variants with dlopen.
patch("lib/decorations.c", "void init_decorations() {",
      "extern void decor_init(void);\n\nvoid init_decorations() {")
patch("lib/decorations.c", """	if (!theme || !strcmp(theme, "simple")) {
		initialize_simple();
	} else {""",
"""	if (!theme || !strcmp(theme, "simple")) {
		initialize_simple();
	} else if (!strcmp(theme, "fancy")) {
		decor_init();
		return;
	} else {""")
patch("apps/panel.c", """	/* Initialize requested widgets */
	const char * widgets_to_load[] = {
		"appmenu",
		"windowlist",
		"volume",
		"network",
		"weather",
		"date",
		"clock",
		"logout",
		NULL
	};

	for (const char ** widget = widgets_to_load; *widget; widget++) {
		char lib_name[200];
		char func_name[200];

		snprintf(lib_name, 200, "libtoaru_panel_%s.so", *widget);
		snprintf(func_name, 200, "widget_init_%s", *widget);

		void * lib = dlopen(lib_name, 0);
		if (!lib) {
			fprintf(stderr, "panel: failed to load widget '%s'\\n", *widget);
		} else {
			void (*widget_init)(void) = dlsym(lib, func_name);
			if (!widget_init) {
				fprintf(stderr, "panel: failed to initialize widget '%s'\\n", *widget);
			} else {
				widget_init();
			}
		}
	}
""",
"""	/* Statically linked widgets from libtoaru.a. */
	extern struct PanelWidget * widget_init_appmenu(void);
	extern struct PanelWidget * widget_init_windowlist(void);
	extern struct PanelWidget * widget_init_volume(void);
	extern struct PanelWidget * widget_init_network(void);
	extern struct PanelWidget * widget_init_weather(void);
	extern struct PanelWidget * widget_init_date(void);
	extern struct PanelWidget * widget_init_clock(void);
	extern struct PanelWidget * widget_init_logout(void);
	struct PanelWidget * (*widgets_to_load[])(void) = {
		widget_init_appmenu,
		widget_init_windowlist,
		widget_init_volume,
		widget_init_network,
		widget_init_weather,
		widget_init_date,
		widget_init_clock,
		widget_init_logout,
		NULL
	};
	for (struct PanelWidget * (**widget)(void) = widgets_to_load; *widget; widget++) {
		(*widget)();
	}
""")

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

# ARM64 sqrt and setjmp/longjmp are assembled by GNU as in libc-rt-aarch64.S.
patch("libc/arch/aarch64/bad.c", """double sqrt(double x) {
	asm volatile ("fsqrt %d0, %d1" : "=w"(x) : "w"(x));
	return x;
}""",
"""extern double __tcc_a64_sqrt(double);
double sqrt(double x) { return __tcc_a64_sqrt(x); }""")
with open(path("libc/arch/aarch64/setjmp.c"), "w", encoding="utf-8") as f:
    f.write("/* TinyCC build: setjmp and longjmp are in toaruos-tcc/libc-rt-aarch64.S. */\n")
print("  %-38s external assembly" % "libc/arch/aarch64/setjmp.c")

# ARM64 module cache and barrier instructions have GNU as helpers in the kernel.
patch("modules/ac97.c", "#include <kernel/mod/snd.h>",
      "#include <kernel/mod/snd.h>\n\nextern void __arch_isb_dsb_sy(void);")
patch("modules/ac97.c", 'asm volatile ("isb" ::: "memory");', "__arch_isb_dsb_sy();")

patch("modules/e1000.c", "#include <net/if.h>",
      """#include <net/if.h>

extern void __arch_dmb_sy_isb(void);
extern void __arch_isb_dsb_sy(void);
extern void __arch_dc_ivac_dsb_sy(unsigned long);
extern void __arch_dc_cvac(unsigned long);""")
patch("modules/e1000.c", """static uint32_t mmio_read32(uintptr_t addr) {
	asm volatile ("dc ivac, %0\\ndsb sy\\nisb\\n" :: "r"(addr) : "memory");
	uint32_t res = *((volatile uint32_t*)(addr));
	asm volatile ("dmb ish" ::: "memory");
	return res;
}
static void mmio_write32(uintptr_t addr, uint32_t val) {
	(*((volatile uint32_t*)(addr))) = val;
	asm volatile ("dsb ishst\\nisb\\ndc cvac, %0\\n" :: "r"(addr) : "memory");
}
static void cache_invalidate(void *addr) {
	uintptr_t a = (uintptr_t)addr;
	for (uintptr_t x = 0; x < 4096; x += 64) {
		asm volatile ("dc ivac, %0\\n" :: "r"(a + x) : "memory");
	}
	asm volatile ("dsb sy\\nisb":::"memory");
}

static void cache_clean(void *addr) {
	uintptr_t a = (uintptr_t)addr;
	asm volatile ("dmb ish" ::: "memory");
	for (uintptr_t x = 0; x < 4096; x += 64) {
		asm volatile ("dc cvac, %0" :: "r"(a + x) : "memory");
	}
	asm volatile ("dsb sy\\nisb":::"memory");
}""",
"""static uint32_t mmio_read32(uintptr_t addr) {
	__arch_dc_ivac_dsb_sy(addr);
	uint32_t res = *((volatile uint32_t*)(addr));
	__arch_dmb_sy_isb();
	return res;
}
static void mmio_write32(uintptr_t addr, uint32_t val) {
	(*((volatile uint32_t*)(addr))) = val;
	__arch_dmb_sy_isb();
	__arch_dc_cvac(addr);
}
static void cache_invalidate(void *addr) {
	uintptr_t a = (uintptr_t)addr;
	for (uintptr_t x = 0; x < 4096; x += 64) {
		__arch_dc_ivac_dsb_sy(a + x);
	}
	__arch_dmb_sy_isb();
}

static void cache_clean(void *addr) {
	uintptr_t a = (uintptr_t)addr;
	__arch_dmb_sy_isb();
	for (uintptr_t x = 0; x < 4096; x += 64) {
		__arch_dc_cvac(a + x);
	}
	__arch_dmb_sy_isb();
}""")
patch("modules/e1000.c", 'asm volatile ("isb" ::: "memory");', "__arch_isb_dsb_sy();", 3)
patch("modules/e1000.c", 'asm volatile ("dmb ish\\nisb" ::: "memory");', "__arch_dmb_sy_isb();", 2)
patch("modules/e1000.c", 'asm volatile ("dc ivac, %0\\ndsb sy\\n" :: "r"(&device->tx[sent]) : "memory");',
      "__arch_dc_ivac_dsb_sy((uintptr_t)&device->tx[sent]);")
patch("modules/e1000.c", "__sync_synchronize();", "__arch_dmb_sy_isb();", 3)

# TinyCC 0.9.28 has no __VA_OPT__. Two printf calls are equivalent here and
# also work when the format has no additional arguments.
patch("modules/ext2.c",
      '#define debug_print(lvl, str, ...) do { if (this->flags & EXT2_FLAG_LOUD) { printf("ext2: %s: " str "\\n", #lvl __VA_OPT__(,) __VA_ARGS__); } } while (0)',
      '#define debug_print(lvl, ...) do { if (this->flags & EXT2_FLAG_LOUD) { printf("ext2: %s: ", #lvl); printf(__VA_ARGS__); printf("\\n"); } } while (0)')

print("patch-userland-arm64.py: done")
