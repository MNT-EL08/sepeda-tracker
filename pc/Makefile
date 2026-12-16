CC           = gcc
SRC_DIR      = ../Arduino/Tracker/src
REAL_MODULES ?= 1
CFLAGS       = -Wall -Wextra -std=c99 -O2 -I$(SRC_DIR) -DTRACKER_USE_REAL_MODULES=$(REAL_MODULES)
LDFLAGS      = -lm

SHARED_HDRS = $(SRC_DIR)/common_types.h $(SRC_DIR)/config.h $(SRC_DIR)/hal.h

REAL_SRCS = $(SRC_DIR)/gps_uart.c \
            $(SRC_DIR)/nmea_parser.c \
            $(SRC_DIR)/gps_validate.c \
            $(SRC_DIR)/filter.c \
            $(SRC_DIR)/outlier_gate.c \
            $(SRC_DIR)/geo_math.c \
            $(SRC_DIR)/geofence.c \
            $(SRC_DIR)/alert.c \
            $(SRC_DIR)/emergency_if.c

TARGETS = synth_gen sim_tracker analyze_log

.PHONY: all test clean

all: $(TARGETS)

test:
	$(CC) $(CFLAGS) ../tests/test_filter.c $(SRC_DIR)/filter.c $(SRC_DIR)/outlier_gate.c $(SRC_DIR)/geo_math.c -o test_filter $(LDFLAGS)
	$(CC) $(CFLAGS) -I. ../tests/test_protocol_logger.c $(SRC_DIR)/protocol.c $(SRC_DIR)/logger.c $(SRC_DIR)/memory_monitor.c log_reader.c stats.c -o test_protocol_logger $(LDFLAGS)
	./test_filter
	./test_protocol_logger

synth_gen: synth_gen.c $(SHARED_HDRS)
	$(CC) $(CFLAGS) synth_gen.c -o $@ $(LDFLAGS)

SIM_SRCS = hal_pc.c \
           $(SRC_DIR)/main_tracker.c \
           $(SRC_DIR)/logger.c \
           $(SRC_DIR)/protocol.c \
           $(SRC_DIR)/memory_monitor.c

ifeq ($(REAL_MODULES),1)
SIM_SRCS += $(REAL_SRCS)
endif

sim_tracker: $(SIM_SRCS) \
             $(SHARED_HDRS) \
             $(SRC_DIR)/main_tracker.h \
             $(SRC_DIR)/logger.h \
             $(SRC_DIR)/protocol.h \
             $(SRC_DIR)/memory_monitor.h \
             $(SRC_DIR)/alert.h \
             $(SRC_DIR)/emergency_if.h
	$(CC) $(CFLAGS) $(SIM_SRCS) -o $@ $(LDFLAGS)

analyze_log: analyze_log.c \
             log_reader.c \
             stats.c \
             plot_export.c \
             $(SRC_DIR)/protocol.c \
             $(SHARED_HDRS) \
             $(SRC_DIR)/geo_polygon_data.h \
             log_reader.h \
             stats.h \
             plot_export.h \
             $(SRC_DIR)/protocol.h
	$(CC) $(CFLAGS) \
		analyze_log.c \
		log_reader.c \
		stats.c \
		plot_export.c \
		$(SRC_DIR)/protocol.c \
		-o $@ $(LDFLAGS)

clean:
	rm -f $(TARGETS) test_filter test_protocol_logger *.exe *.svg *.gp *.dat