# mk/kconfig.mk - The Kconfig tools. They are not part of this repository: the
# first use clones them (from upstream) into tools/kconfig.

KCONFIG_DIR := tools/kconfig
KCONFIG := configs/Kconfig

# Kconfig tool source (kconfiglib), pinned to one commit: a clean checkout
# builds with the tools this commit was tested with, not with whatever the
# default branch holds that day. Moving the pin is a change of this file.
KCONFIGLIB_REPO := https://github.com/sysprog21/Kconfiglib
KCONFIGLIB_REV := 6d9102abd55b614d3c6133529ffa40dbea7fd2cf

# Download and setup Kconfig tools if missing. The commit is fetched by its id
# into a scratch directory and checked to be the pinned one before it is moved
# into place, so an interrupted or mismatched fetch leaves nothing behind.
$(KCONFIG_DIR)/kconfiglib.py:
	@echo "  CLONE   Kconfiglib $(KCONFIGLIB_REV)"
	@rm -rf $(KCONFIG_DIR).tmp && mkdir -p $(KCONFIG_DIR).tmp && \
	    git -C $(KCONFIG_DIR).tmp init -q && \
	    git -C $(KCONFIG_DIR).tmp fetch -q --depth=1 $(KCONFIGLIB_REPO) $(KCONFIGLIB_REV) && \
	    git -C $(KCONFIG_DIR).tmp checkout -q FETCH_HEAD && \
	    test "$$(git -C $(KCONFIG_DIR).tmp rev-parse HEAD)" = "$(KCONFIGLIB_REV)" && \
	    rm -rf $(KCONFIG_DIR) && mv $(KCONFIG_DIR).tmp $(KCONFIG_DIR) || \
	    { rm -rf $(KCONFIG_DIR).tmp; echo "cannot fetch Kconfiglib $(KCONFIGLIB_REV)" >&2; exit 1; }
	@echo "Kconfig tools installed to $(KCONFIG_DIR)"

# Ensure all Kconfig tools exist
$(KCONFIG_DIR)/menuconfig.py $(KCONFIG_DIR)/defconfig.py $(KCONFIG_DIR)/genconfig.py \
$(KCONFIG_DIR)/oldconfig.py $(KCONFIG_DIR)/savedefconfig.py: $(KCONFIG_DIR)/kconfiglib.py
