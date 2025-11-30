# This must be at the top of the top-level makefile.
# Set top_srcdir to the path of this makefile, relative to the current (build)
# directory and include top.mk with a path based off of the variable. 
top_srcdir:=$(dir $(lastword $(MAKEFILE_LIST)))
include $(top_srcdir)/tools/build/top.mk

# Define the customary default rule with all targets that should be built
# By default, build all defined programs, using this helper target
all: .all-programs

# Include-mk all makefile fragments for top-level modules and any dependencies
# that aren't recursively included by those. Paths are relative to the path
# of the file where they are specified (this file).
$(call include-mk,lib/cube/cube.mk)
$(call include-mk,lib/lvgl.mk)
$(call include-mk,src/main.mk)

.all-programs: $(PROGRAMS)
.PHONY: all .all-programs

# Include rules.mk last. Must be based off of $(top_srcdir).
include $(top_srcdir)/tools/build/rules.mk

