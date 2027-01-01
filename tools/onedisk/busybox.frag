# The one-disk system: a shell and the plain file commands. What a game disk
# can do without is left out, so Bit Rink fits
# CONFIG_VI is not set
# CONFIG_SED is not set
# CONFIG_GREP is not set
# CONFIG_EGREP is not set
# CONFIG_FGREP is not set
# CONFIG_XARGS is not set
# CONFIG_TOP is not set
# CONFIG_SORT is not set
# CONFIG_UNIQ is not set
# CONFIG_TR is not set
# CONFIG_CUT is not set
# CONFIG_EXPR is not set
# CONFIG_DD is not set
# CONFIG_DU is not set
# CONFIG_TEE is not set
# CONFIG_TAIL is not set
# CONFIG_SEQ is not set
# CONFIG_CMP is not set
# CONFIG_PGREP is not set
# CONFIG_PKILL is not set
# CONFIG_EJECT is not set
# CONFIG_STTY is not set
# CONFIG_READLINK is not set
# CONFIG_NPROC is not set
# CONFIG_TTYSIZE is not set
# CONFIG_YES is not set
# CONFIG_LINK is not set
# CONFIG_UNLINK is not set
# CONFIG_MOUNTPOINT is not set
# (the C library's sums together, in reach of each other: as build-userland.sh's programs)
CONFIG_EXTRA_LDFLAGS="-Wl,-elf2flt -Wl,-move-rodata -Wl,-u,__mulsi3,-u,__divsi3,-u,__udivsi3,-u,__modsi3,-u,__umodsi3"
