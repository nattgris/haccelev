srcdir:=

VPATH:=$(top_srcdir)

ifneq ($(GCC_PREFIX),)
AR=$(GCC_PREFIX)gcc-ar
AS=$(GCC_PREFIX)as
CC=$(GCC_PREFIX)gcc
LD=$(GCC_PREFIX)ld
OBJCOPY=$(GCC_PREFIX)objcopy
OBJDUMP=$(GCC_PREFIX)objdump
SIZE=$(GCC_PREFIX)size
STRIP=$(GCC_PREFIX)strip
endif

define fixvars
$(1)_SRCDIR:=$(2)
$(1)_SOURCES:=$$(addprefix $(2),$$($(1)_SOURCES))
$(1)_HEADERS:=$$(addprefix $(2),$$($(1)_HEADERS))
$(1)_EXTRADEPS:=$$($(1)_EXTRADEPS) $(3) $$(MAKEFILE_LIST)
endef

define include-mk-inner
LIBRARY:=
PROGRAM:=
srcdir:=$$(srcdir)$$(dir $(1))
include $$(top_srcdir)$(2)$(1)
$$(foreach name,$$(LIBRARY) $$(PROGRAM),$$(eval $$(call fixvars,$$(name),$$(srcdir),$$(top_srcdir)$(2)$(1))))
LIBRARIES+=$$(LIBRARY)
PROGRAMS+=$$(PROGRAM)
srcdir:=$(2)
LIBRARY:=$(3)
PROGRAM:=$(4)
endef

LIBRARIES:=
PROGRAMS:=
ALL_OBJS:=
CLEAN_FILES:=

# Pass extra parameters to be able to restore clobbered variables even during recursive calls
include-mk=$(eval $(call include-mk-inner,$(1),$(srcdir),$(LIBRARY),$(PROGRAM)))

# Include file with config variables, if one exists
-include config.mk
