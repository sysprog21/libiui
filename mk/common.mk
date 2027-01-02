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
# Each object writes a .d file next to it; it is read back at the bottom of
# the expansion.
define build-tree
$(1)/$(2).objs := $(patsubst %.c,$(1)/$(2)/%.o,$(4))

$$($(1)/$(2).objs): $(1)/$(2)/%.o: %.c $(9)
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
