#!/usr/bin/env python3
"""TinyCC compatibility patches for the Kuroko submodule (run after checkout)."""
import os
import sys

SRC = os.path.abspath(sys.argv[1])
p = os.path.join(SRC, "kuroko/src/sys.c")
with open(p, encoding="utf-8") as f:
    text = f.read()
old = "#if (defined(__GNUC__) || defined(__GNUG__)) && !(defined(__clang__) || defined(__INTEL_COMPILER))\n# define KRK_BUILD_COMPILER \"GCC \" __VERSION__"
new = "#if defined(__TINYC__)\n# define KRK_BUILD_COMPILER \"TinyCC 0.9.28\"\n#elif (defined(__GNUC__) || defined(__GNUG__)) && !(defined(__clang__) || defined(__INTEL_COMPILER))\n# define KRK_BUILD_COMPILER \"GCC \" __VERSION__"
if old in text:
    with open(p, "w", encoding="utf-8") as f:
        f.write(text.replace(old, new, 1))
    print("patch-kuroko.py: KRK_BUILD_COMPILER = TinyCC 0.9.28")
elif "TinyCC 0.9.28" not in text:
    sys.exit("patch-kuroko.py: compiler version block not found")

# GCC also predefines plain char limits; ToaruOS ships a dummy limits.h.
limits = os.path.join(SRC, "base/usr/include/limits.h")
with open(limits, encoding="utf-8") as f:
    text = f.read()
if "#define CHAR_MAX" not in text:
    text = text.replace("#define SCHAR_MAX 127", "#define SCHAR_MAX 127\n#define CHAR_MIN (-128)\n#define CHAR_MAX 127", 1)
    with open(limits, "w", encoding="utf-8") as f:
        f.write(text)
    print("patch-kuroko.py: CHAR_MIN/CHAR_MAX added to limits.h")

# TinyCC gives this static compatibility function external linkage under the
# reserved builtin name, colliding with libtcc1.a. Give it a private name.
dict_c = os.path.join(SRC, "kuroko/src/obj_dict.c")
with open(dict_c, encoding="utf-8") as f:
    text = f.read()
if "__builtin_clz" in text:
    text = text.replace("__builtin_clz", "krk_tcc_clz")
    with open(dict_c, "w", encoding="utf-8") as f:
        f.write(text)
    print("patch-kuroko.py: obj_dict clz helper renamed")

# TinyCC 0.9.28 has no C11 U"..." string literals.
bim_c = os.path.join(SRC, "bim/bim.c")
with open(bim_c, encoding="utf-8") as f:
    text = f.read()
old = 'uint32_t pairs[] = U"()[]{}<>";'
new = "uint32_t pairs[] = {'(',')','[',']','{','}','<','>',0};"
if old in text:
    with open(bim_c, "w", encoding="utf-8") as f:
        f.write(text.replace(old, new, 1))
    print("patch-kuroko.py: bim UTF-32 literal expanded")

cmp_c = os.path.join(SRC, "apps/cmp.c")
with open(cmp_c, encoding="utf-8") as f:
    text = f.read()
old = """		if (__builtin_mul_overflow(out, amount, &out)) {
			fprintf(stderr, "%s: '%s' is too big\\n", argv[0], c);
			return 1;
		}"""
new = """		if (amount && out > SIZE_MAX / amount) {
			fprintf(stderr, "%s: '%s' is too big\\n", argv[0], c);
			return 1;
		}
		out *= amount;"""
if old in text:
    with open(cmp_c, "w", encoding="utf-8") as f:
        f.write(text.replace(old, new, 1))
    print("patch-kuroko.py: cmp size_t overflow check")

ext2_c = os.path.join(SRC, "modules/ext2.c")
with open(ext2_c, encoding="utf-8") as f:
    text = f.read()
old = '#define debug_print(lvl, str, ...) do { if (this->flags & EXT2_FLAG_LOUD) { printf("ext2: %s: " str "\\n", #lvl __VA_OPT__(,) __VA_ARGS__); } } while (0)'
new = '#define debug_print(lvl, ...) do { if (this->flags & EXT2_FLAG_LOUD) { printf("ext2: %s: ", #lvl); printf(__VA_ARGS__); printf("\\n"); } } while (0)'
if old in text:
    with open(ext2_c, "w", encoding="utf-8") as f:
        f.write(text.replace(old, new, 1))
    print("patch-kuroko.py: ext2 debug macro without __VA_OPT__")
