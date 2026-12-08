#pragma once

#include "comm/RaceTrace.h"

#ifdef LFR_ESP32S3
/** Stores one completed training trace in the dedicated S3 flash partition. */
bool archiveRaceTrace(const RaceTrace& trace);
/** Calls the receiver while the validated flash mapping is available. */
bool readRaceTraceArchive(void (*receive)(const RaceTraceFrame*, uint32_t, uint32_t));
#endif
