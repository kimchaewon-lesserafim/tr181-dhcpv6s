include ../test_defines.mk

TARGET = run_test
SOURCES += $(wildcard ./*.c)
OBJECTS = $(addprefix $(OBJDIR)/,$(notdir $(SOURCES:.c=.o)))

WRAP_FUNC =-Wl,--wrap=
# to avoid this wrap I should add amxm dummy modules that can be loaded, but for now...
MOCK_WRAP = amxm_so_open \
            netmodel_initialize

LDFLAGS += -g $(addprefix $(WRAP_FUNC),$(MOCK_WRAP))

include ../test_targets.mk