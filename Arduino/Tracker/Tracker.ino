/*
 * Tracker.ino - Wrapper tipis Arduino IDE.
 * Seluruh logika inti berada di dalam folder src/ dalam bahasa C murni.
 */
#include "src/main_tracker.h"

static TrackerAppState g_tracker_app;

void setup() {
    tracker_init(&g_tracker_app);
}

void loop() {
    tracker_step(&g_tracker_app);
}