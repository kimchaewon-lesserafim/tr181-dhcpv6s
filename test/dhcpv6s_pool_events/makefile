include ../test_defines.mk

TARGET = run_test
SOURCES += $(wildcard ./*.c)
OBJECTS = $(addprefix $(OBJDIR)/,$(notdir $(SOURCES:.c=.o)))

WRAP_FUNC=-Wl,--wrap=
MOCK_WRAP=amxm_so_open \
          amxm_close_all \
          amxm_execute_function \
          netmodel_openQuery_getIPv6Prefixes \
          netmodel_openQuery_getAddrs \
          netmodel_hasFlag \
          netmodel_getAddrs \
          netmodel_getFirstParameter \
          netmodel_closeQuery \
          netmodel_initialize

LDFLAGS += -g $(addprefix $(WRAP_FUNC),$(MOCK_WRAP))

include ../test_targets.mk
