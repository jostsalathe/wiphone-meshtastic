/*
 * mesh_duty_cycle.h — conservative rolling-hour airtime budget for EU_868.
 *
 * The 10% sub-band permits at most 360 seconds of transmitter airtime in any
 * rolling hour. The limiter keeps one-minute buckets and includes the current
 * minute plus the previous 60 minutes. That window is deliberately up to one
 * minute wider than the legal window, so bucket boundaries can only delay a
 * frame; they cannot let extra airtime through.
 *
 * Pure arithmetic/state. Every successful startSend() is charged its predicted
 * LoRa airtime, including relays and frames that later time out. A failed
 * startSend() is not charged.
 */

#ifndef MESH_DUTY_CYCLE_H
#define MESH_DUTY_CYCLE_H

#include <stdint.h>

#define MESH_DUTY_WINDOW_MS       3600000UL
#define MESH_DUTY_LIMIT_MS         360000UL  // 10% of one hour
#define MESH_DUTY_BUCKET_MS         60000UL
#define MESH_DUTY_BUCKET_COUNT          61   // current minute + previous 60

struct MeshDutyBucket {
  uint32_t minute;
  uint32_t airtimeMs;
  bool     valid;
};

struct MeshDutyCycle {
  uint32_t lastTickMs;
  uint32_t minute;
  bool     initialized;
  MeshDutyBucket buckets[MESH_DUTY_BUCKET_COUNT];
};

void meshDutyCycleInit(MeshDutyCycle* duty, uint32_t nowMs);

/* True when this frame's predicted airtime fits in the remaining budget. This
 * also advances the minute clock and expires old buckets. */
bool meshDutyCycleCanStart(MeshDutyCycle* duty, uint32_t nowMs, uint32_t airtimeMs);

/* Charge a frame only after the radio has accepted and started it. */
void meshDutyCycleRecord(MeshDutyCycle* duty, uint32_t nowMs, uint32_t airtimeMs);

#endif // MESH_DUTY_CYCLE_H
