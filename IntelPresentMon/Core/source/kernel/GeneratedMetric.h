// Copyright (C) 2026 Intel Corporation
// SPDX-License-Identifier: MIT
#pragma once
#include <PresentMonAPI2/PresentMonAPI.h>
#include <array>
#include <cstdint>

namespace p2c::kern
{
    // Metrics that are measured after external frame generation.  They are identified by the ID of the regular
    // metric plus an offset, so that widgets can use them like any other metric.
    inline constexpr int32_t generatedMetricOffset = 0x10000;
    inline constexpr std::array generatedMetricSources{
        PM_METRIC_PRESENTED_FPS,
        PM_METRIC_DISPLAYED_FPS,
        PM_METRIC_PRESENTED_FRAME_TIME,
        PM_METRIC_DISPLAYED_FRAME_TIME,
        PM_METRIC_UNTIL_DISPLAYED,
    };
    // shown when the loadout has no generated metrics
    inline constexpr std::array defaultGeneratedMetricSources{ PM_METRIC_PRESENTED_FPS, PM_METRIC_DISPLAYED_FPS };

    constexpr bool IsGeneratedMetric(int32_t metricId)
    {
        return metricId >= generatedMetricOffset;
    }
    constexpr int32_t MakeGeneratedMetricId(PM_METRIC source)
    {
        return (int32_t)source + generatedMetricOffset;
    }
    // returns the metric that describes the given metric in the introspection data
    constexpr PM_METRIC GetSourceMetric(int32_t metricId)
    {
        return (PM_METRIC)(IsGeneratedMetric(metricId) ? metricId - generatedMetricOffset : metricId);
    }
}
