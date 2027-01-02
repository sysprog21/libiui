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
# version banner of the compiler and the compile flags (CFLAGS), and on
# <root>/<name>.flags.stamp, which adds the flags of the tree itself (cflags,
# includes, libs, LDFLAGS); the output depends on the second one too, so a
# change of link flags relinks. Both stamps are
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
#
# The compiler is asked for its version banner once per make run and compiler
# command, whatever the number of trees: _cc_cmds lists the commands asked (each
# with the characters make reads in a word replaced, cc-word), _ccb.<n> holds the
# banner of the n-th. The script prints the banner with every character outside
# a plain set replaced, so that it can be kept as it is.
#
# The script prints nothing else; the shell echoes a marker after it succeeds,
# and no marker is an error. (make 3.81, on macOS, has no .SHELLSTATUS to test.)
cc-quote = '$(subst ','\'',$(1))'
CC_STAMP_SH := $(dir $(lastword $(MAKEFILE_LIST)))../scripts/cc-stamp.sh
CC_STAMP_OK := cc-stamp-written

cc-space := $(subst x, ,x)
cc-hash := \#
cc-tab := $(subst x,	,x)
cc-word = $(subst $(cc-tab),!T!,$(subst $(cc-hash),!H!,$(subst $$,!D!,$(subst \,!L!,$(subst %,!P!,$(subst $(cc-space),!S!,$(subst !,!B!,$(1))))))))
_cc_cmds :=
_cc_idx :=
cc-pos = $(strip $(foreach n,$(_cc_idx),$(if $(filter $(call cc-word,$(1)),$(word $(n),$(_cc_cmds))),$(n))))
cc-banner = $(if $(cc-pos),,$(eval _cc_cmds += $(call cc-word,$(1)))$(eval _cc_idx += $(words $(_cc_idx) x))$(eval _ccb.$(words $(_cc_idx)) := $(shell PATH=$(call cc-quote,$(PATH)) sh $(call cc-quote,$(CC_STAMP_SH)) --banner $(call cc-quote,$(1)))))$(_ccb.$(cc-pos))

define cc-stamp-rule
_$(2)_stamp_$(1) := 1
_$(2)_stamp_out_$(1) := $$(shell PATH=$$(call cc-quote,$$(PATH)) sh $$(call cc-quote,$$(CC_STAMP_SH)) \
    $$(call cc-quote,$(1)/$(2).stamp) $$(call cc-quote,$$($(4))) $$(call cc-quote,$$($(3))) \
    $$(call cc-quote,$$(call cc-banner,$$($(3)))) && echo $$(CC_STAMP_OK))
$$(if $$(filter $$(CC_STAMP_OK),$$(_$(2)_stamp_out_$(1))),,$$(error cannot write $(1)/$(2).stamp))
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
_flags.$(1)/$(2) = $(5) $$(addprefix -I,$(6)) $(7) $$(LDFLAGS)
$(call cc-stamp,$(1),$(2).flags,CC,_flags.$(1)/$(2))

$(1)/$(2).objs := $(patsubst %.c,$(1)/$(2)/%.o,$(4))

$$($(1)/$(2).objs): $(1)/$(2)/%.o: %.c $(9) $(1)/cc.stamp $(1)/$(2).flags.stamp
	@echo "  CC      $$<"
	@mkdir -p $$(@D)
	$(Q)$$(CCACHE) $$(CC) $$(CFLAGS) $(5) -I$$(dir $(firstword $(9))) $$(addprefix -I,$(6)) \
	    -MMD -MP -MF $$(@:.o=.d) -c -o $$@ $$<

$(3): $$($(1)/$(2).objs) $(8) $(1)/$(2).flags.stamp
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
