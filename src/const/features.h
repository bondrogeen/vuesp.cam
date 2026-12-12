#ifndef VUESP_FEATURES_H
#define VUESP_FEATURES_H

#include "../generated/vuespConfig.h"

// Feature flags come from vuesp.config.yaml through the generated header.
// A build flag such as -DVUESP_MODBUS=1 can still override the generated value.
//
// Sources of disabled features remain in the repository; the feature is either
// excluded from the build or guarded by #if VUESP_*.

/* This device targets ESP32 only; other-MCU builds are not supported. */

#endif
