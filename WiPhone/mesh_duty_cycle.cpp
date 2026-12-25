/* mesh_duty_cycle.cpp — see mesh_duty_cycle.h. */

#include "mesh_duty_cycle.h"
#include <string.h>

static void meshDutyAdvance(MeshDutyCycle* duty, uint32_t nowMs) {
  if (!duty->initialized) {
    meshDutyCycleInit(duty, nowMs);
    return;
  }

  /* Unsigned subtraction remains valid across millis() wrap. */
  const uint32_t elapsedMs = nowMs - duty->lastTickMs;
  const uint32_t elapsedMinutes = elapsedMs / MESH_DUTY_BUCKET_MS;
  if (!elapsedMinutes) {
    return;
  }

  duty->minute += elapsedMinutes;
  duty->lastTickMs += elapsedMinutes * MESH_DUTY_BUCKET_MS;

  /* A gap of 61 minutes makes every old bucket irrelevant. Otherwise age is
   * checked when summing, and overwritten naturally as the ring advances. */
  if (elapsedMinutes >= MESH_DUTY_BUCKET_COUNT) {
    memset(duty->buckets, 0, sizeof(duty->buckets));
  }
}

void meshDutyCycleInit(MeshDutyCycle* duty, uint32_t nowMs) {
  if (!duty) {
    return;
  }
  memset(duty, 0, sizeof(*duty));
  duty->lastTickMs = nowMs;
  duty->initialized = true;
}

bool meshDutyCycleCanStart(MeshDutyCycle* duty, uint32_t nowMs, uint32_t airtimeMs) {
  if (!duty || !airtimeMs || airtimeMs > MESH_DUTY_LIMIT_MS) {
    return false;
  }
  meshDutyAdvance(duty, nowMs);

  uint64_t usedMs = 0;
  for (unsigned i = 0; i < MESH_DUTY_BUCKET_COUNT; ++i) {
    const MeshDutyBucket& bucket = duty->buckets[i];
    if (bucket.valid && (uint32_t)(duty->minute - bucket.minute) < MESH_DUTY_BUCKET_COUNT) {
      usedMs += bucket.airtimeMs;
    }
  }
  return usedMs + airtimeMs <= MESH_DUTY_LIMIT_MS;
}

void meshDutyCycleRecord(MeshDutyCycle* duty, uint32_t nowMs, uint32_t airtimeMs) {
  if (!duty || !airtimeMs) {
    return;
  }
  meshDutyAdvance(duty, nowMs);
  const unsigned slot = duty->minute % MESH_DUTY_BUCKET_COUNT;
  MeshDutyBucket& bucket = duty->buckets[slot];
  if (!bucket.valid || bucket.minute != duty->minute) {
    bucket.minute = duty->minute;
    bucket.airtimeMs = 0;
    bucket.valid = true;
  }
  bucket.airtimeMs += airtimeMs;
}
