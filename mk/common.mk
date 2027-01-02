# mk/common.mk - Generic build rules

# Suppress built-in rules and variables for reproducibility
MAKEFLAGS += --no-builtin-rules --no-builtin-variables

# Verbosity control
ifeq ($(V),1)
    Q :=
else
    Q := @
    MAKEFLAGS += --no-print-directory
endif

# build-tree: compile a list of sources and link them into one output.
#
#   $(eval $(call build-tree,<root>,<name>,<output>,<sources>,<cflags>,
#                            <includes>,<libs>,<inputs>,<config-header>))
#
#   root     directory that holds the object tree
#   name     tree name; sets <root>/<name>.objs to the object list
#   output   file to produce; a name ending in .a is archived, anything else
#            is linked
#   sources  .c files; objects go to <root>/<name>/<source path>.o, so two
#            sources with the same basename never collide
#   cflags   flags for this tree only
#   includes directories for -I (the directory of the config header comes first)
#   libs     link flags placed after the objects
#   inputs   extra files linked in before libs; they are prerequisites too
#   config   generated config header, then any file it derives from; every
#            object depends on them, so a configuration change rebuilds the
#            tree
#
# Every object also depends on <root>/cc.stamp, which holds the path and the
# version banner of the compiler and the compile flags (CFLAGS). The stamp is
# written while the makefiles are read, by scripts/cc-stamp.sh, and only when
# that text changes: switching compilers (a new PATH, MCU_TOOLCHAIN_BIN, CC) or
# flags rebuilds the tree, an unchanged compiler costs nothing, and 'make -q'
# finds a current tree current, because no recipe is left to run for the stamp.
# (Writing happens under -n and -q too: the stamp is the state of the compiler
# and the flags, not of the build.)
#
# CC goes to the script in single quotes and is read by the shell there as in
# a recipe, so a quoted flag such as "-DX=(1)" stays one word; each word is
# resolved on the PATH the recipes use, so a launcher (ccache cc) does not hide
# which compiler runs.
cc-quote = '$(subst ','\'',$(1))'
CC_STAMP_SH := $(dir $(lastword $(MAKEFILE_LIST)))../scripts/cc-stamp.sh

define cc-stamp-rule
_$(2)_stamp_$(1) := 1
$$(shell PATH=$$(call cc-quote,$$(PATH)) sh $$(call cc-quote,$$(CC_STAMP_SH)) \
    $$(call cc-quote,$(1)/$(2).stamp) $$(call cc-quote,$$($(4))) $$(call cc-quote,$$($(3))))
$$(if $$(filter-out 0,$$(.SHELLSTATUS)),$$(error cannot write $(1)/$(2).stamp))
endef

# cc-stamp: <root>/<name>.stamp follows the compiler named by variable <var>
# and the flags in variable <flags> (build-tree uses cc for CC and CFLAGS; a
# rule that builds with another compiler asks for its own stamp and depends on
# it)
define cc-stamp
$$(if $$(_$(2)_stamp_$(1)),,$$(eval $$(call cc-stamp-rule,$(1),$(2),$(3),$(4))))
endef

# Each object writes a .d file next to it; it is read back at the bottom of
# the expansion.
define build-tree
$(call cc-stamp,$(1),cc,CC,CFLAGS)

$(1)/$(2).objs := $(patsubst %.c,$(1)/$(2)/%.o,$(4))

$$($(1)/$(2).objs): $(1)/$(2)/%.o: %.c $(9) $(1)/cc.stamp
	@echo "  CC      $$<"
	@mkdir -p $$(@D)
	$(Q)$$(CCACHE) $$(CC) $$(CFLAGS) $(5) -I$$(dir $(firstword $(9))) $$(addprefix -I,$(6)) \
	    -MMD -MP -MF $$(@:.o=.d) -c -o $$@ $$<

$(3): $$($(1)/$(2).objs) $(8)
ifeq ($(suffix $(3)),.a)
	@echo "  AR      $$@"
	@mkdir -p $$(@D)
	$(Q)rm -f $$@
	$(Q)$$(AR) rcs $$@ $$($(1)/$(2).objs)
else
	@echo "  LD      $$@"
	@mkdir -p $$(@D)
	$(Q)$$(CC) $$(CFLAGS) $(5) -o $$@ $$($(1)/$(2).objs) $(8) $(7) $$(LDFLAGS)
endif

-include $$($(1)/$(2).objs:.o=.d)
endef
