LIBRARY = cube

# Cool trick to extract the list of C-files to be built and the paths to the
# headers from the CubeMX-generated Makefile and set up dependencies such that
# the extracted info is updated when the CubeMX project is regenerated.

# Run a make in a clean environment (to get rid of MAKEFLAGS etc.) in quiet
# dry-run mode, with the CubeMX Makefile. Add an extra rule to print
# arbitrary variables and use this rule to get the C_SOURCES and C_INCLUDE
# etc. values into a file in the correct format, then include that file.

define get-the-stuff :=
$$(info cube_SOURCES=$$(C_SOURCES) $$(ASM_SOURCES)) \
$$(info cube_HEADERS=$$(C_INCLUDES:-I%=%)) \
$$(info cube_CPPFLAGS=$$(C_DEFS)) \
$$(info cube_LDLIBS=-Wl,--no-whole-archive $$(LIBS)) \
$$(info cube_LDFLAGS=$$(filter -specs=%,$$(LDFLAGS)) -Wl,-T$(top_srcdir)$(srcdir)$$(LDSCRIPT) -Wl,--whole-archive) \
$$(info TARGET_ARCH=$$(MCU))
endef

cube_gen.mk: $(top_srcdir)$(srcdir)Makefile $(lastword $(MAKEFILE_LIST))
	env -i make -nqRr -f $< --eval='get-the-stuff: ;$(get-the-stuff)' get-the-stuff > $@

-include cube_gen.mk
