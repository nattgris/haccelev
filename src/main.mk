# The name(s) of programs to define
PROGRAM = $(MAIN)

# List of all source files that makes up this program/library
$(MAIN)_SOURCES = \
analog.c \
data.c \
display.c \
j1772.c \
link/cobs.c \
link/crc16_modbus.c \
link/link.c \
link_port.c \
main.c \
meter.c \
protect.c \
reboot.c \
settings.c \
ui.c \

# List of libraries that should be linked with this program. The name must be
# defined as a LIBRARY in one of the include-mked modules.
$(MAIN)_LIBS = cube lvgl
$(MAIN)_LDFLAGS = -Wl,-Map=$(MAIN).map

$(MAIN).lst: $(MAIN)
	$(OBJDUMP) -S $^ > $@

$(MAIN).size: | $(MAIN)
	$(SIZE) $(MAIN)
.PHONY: $(MAIN).size

all: $(MAIN).size

$(MAIN)_CLEANFILES = $(MAIN).map $(MAIN).lst

# Include-mk sub-modules that we depend on and that are located in known
# subdirectories. If their locations are unknown, dependencies have to be
# include-mked from the project makefile instead.
