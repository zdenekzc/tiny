# qedit support sources

These files are the compiler-independent part of the qview support tree,
imported at revision `20052153e38deb926f766dc77885b9e2917b7681`.
They are kept here so both the Linux and ToaruOS qedit builds work without
another source checkout.

The compiler-only includes in `qview/opt.cc` and `qview/code-utils.cc` are
guarded by `USE_CMM`. The optional C-- integration is not part of this subset.
