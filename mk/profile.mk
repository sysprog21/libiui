# mk/profile.mk - Build one profile. The Makefile runs it as
#   $(MAKE) -f mk/profile.mk PROFILE=<name> <goals>
# Everything here belongs to that one profile, so its CONFIG_ symbols, flags
# and objects cannot leak into another.

include mk/profiles.mk

ifeq ($(filter $(PROFILE),$(PROFILES)),)
    $(error unknown profile '$(PROFILE)'; choose one of: $(PROFILES))
endif

O ?= .build
ifeq ($(O),)
    override O := .build
endif
V ?=
T := $(O)/$(PROFILE)
KIND := $(PROFILE_KIND.$(PROFILE))
include mk/kconfig.mk

# The configuration: .config for the default profile, a file generated from the
# profile's defconfig for the others. Both give the iui_config.h of the tree.
ifeq ($(PROFILE),default)
    CONFIG_FILE := .config
else
    CONFIG_FILE := $(T)/.config
endif
CONFIG_HEADER := $(T)/iui_config.h

-include $(CONFIG_FILE)

ifeq ($(PROFILE),default)
ifneq ($(CONFIG_CONFIGURED),y)
    $(info )
    $(info *** Configuration file ".config" not found!)
    $(info *** Please run 'make config' or 'make defconfig' first.)
    $(info )
    $(error Configuration required)
endif
endif

# A symbol that is not set is absent from the file: give every one a value, so
# 'make --warn-undefined-variables' stays quiet.
$(foreach s,$(shell sed -n 's/^config[[:space:]]*\([A-Za-z0-9_]*\).*/\1/p' $(KCONFIG)),$(eval CONFIG_$(s) ?=))

include mk/toolchain.mk
include mk/deps.mk
include mk/common.mk
include mk/modules.mk
include mk/sources.mk

ifneq ($(PROFILE),default)
$(CONFIG_FILE): $(PROFILE_DEFCONFIG.$(PROFILE)) $(KCONFIG) $(KCONFIG_DIR)/defconfig.py
	@echo "  GEN     $@"
	@mkdir -p $(@D)
	@KCONFIG_CONFIG=$@ python3 $(KCONFIG_DIR)/defconfig.py --kconfig $(KCONFIG) $< >/dev/null
endif

# genconfig leaves an unchanged header alone; touch it so that make sees it is
# newer than the configuration.
$(CONFIG_HEADER): $(CONFIG_FILE) $(KCONFIG) $(KCONFIG_DIR)/genconfig.py
	@echo "  GEN     $@"
	@mkdir -p $(@D)
	@KCONFIG_CONFIG=$(CONFIG_FILE) python3 $(KCONFIG_DIR)/genconfig.py --header-path $@ $(KCONFIG)
	@touch $@

# Nyancat animation data is generated from upstream when the demo is enabled,
# into the tree, so the source tree stays clean.
ifeq ($(CONFIG_DEMO_NYANCAT),y)
NYANCAT_DATA := $(T)/nyancat-data.h
$(NYANCAT_DATA):
	@echo "  GEN     $@"
	@mkdir -p $(@D)
	@python3 scripts/gen-nyancat-data.py -o $@
endif

include mk/$(KIND).mk
