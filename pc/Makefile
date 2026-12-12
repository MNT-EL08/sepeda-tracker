CC      = gcc
SRC_DIR = ../Arduino/Tracker/src
CFLAGS  = -Wall -Wextra -std=c99 -O2 -I$(SRC_DIR)
LDFLAGS = -lm

SHARED_HDRS = $(SRC_DIR)/common_types.h $(SRC_DIR)/config.h $(SRC_DIR)/hal.h

TARGETS = synth_gen sim_tracker analyze_log

.PHONY: all clean

all: $(TARGETS)

synth_gen: synth_gen.c $(SHARED_HDRS)
	$(CC) $(CFLAGS) synth_gen.c -o $@ $(LDFLAGS)

sim_tracker: hal_pc.c \
             $(SRC_DIR)/main_tracker.c \
             $(SRC_DIR)/logger.c \
             $(SRC_DIR)/protocol.c \
             $(SRC_DIR)/memory_monitor.c \
             $(SHARED_HDRS) \
             $(SRC_DIR)/main_tracker.h \
             $(SRC_DIR)/logger.h \
             $(SRC_DIR)/protocol.h \
             $(SRC_DIR)/memory_monitor.h
	$(CC) $(CFLAGS) \
		hal_pc.c \
		$(SRC_DIR)/main_tracker.c \
		$(SRC_DIR)/logger.c \
		$(SRC_DIR)/protocol.c \
		$(SRC_DIR)/memory_monitor.c \
		-o $@ $(LDFLAGS)

analyze_log: analyze_log.c \
             log_reader.c \
             stats.c \
             plot_export.c \
             $(SRC_DIR)/protocol.c \
             $(SHARED_HDRS) \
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
	rm -f $(TARGETS) *.exe *.svg *.gp *.dat