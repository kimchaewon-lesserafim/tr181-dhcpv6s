include ../test_defines.mk

TARGET = run_test
SOURCES += $(wildcard ./*.c)
OBJECTS = $(addprefix $(OBJDIR)/,$(notdir $(SOURCES:.c=.o)))

WRAP_FUNC=-Wl,--wrap=
MOCK_WRAP=amxm_so_open \
          amxm_execute_function \
          amxb_get \
          amxb_call \
          netmodel_openQuery_getIPv6Prefixes \
          netmodel_openQuery_getAddrs \
          netmodel_hasFlag \
          netmodel_closeQuery \
          netmodel_initialize

LDFLAGS += -g $(addprefix $(WRAP_FUNC),$(MOCK_WRAP))

include ../test_targets.mk
