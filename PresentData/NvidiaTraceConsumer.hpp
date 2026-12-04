// Copyright (c) 2025 NVIDIA CORPORATION & AFFILIATES. All rights reserved
// SPDX-License-Identifier: MIT
#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <unordered_map>
#include <windows.h>
#include <evntcons.h> // must include after windows.h

struct NvFlipRequest {
    uint64_t FlipDelay;
    uint32_t FlipToken;
};

// Returns the flip time reported by the driver, corrected to be near the time of the event.
//
// The driver may report a flip time that is slightly before the event with an
// extra 2^32 ticks (about 430 seconds) added. Flips are never scheduled that
// far from the event, so only the low 32 bits of the difference are used.
inline uint64_t CorrectNvFlipTime(uint64_t reportedFlipTime, uint64_t eventTime)
{
    return eventTime + (int64_t)(int32_t)(uint32_t)(reportedFlipTime - eventTime);
}

struct NVTraceConsumer
{
    NVTraceConsumer();
    ~NVTraceConsumer();

    NVTraceConsumer(const NVTraceConsumer&) = delete;
    NVTraceConsumer& operator=(const NVTraceConsumer&) = delete;
    NVTraceConsumer(NVTraceConsumer&&) = delete;
    NVTraceConsumer& operator=(NVTraceConsumer&&) = delete;

    // ThreaId -> NV FlipRequest
    std::unordered_map<uint32_t, NvFlipRequest> mNvFlipRequestByThreadId;
    // vidPnSourceId -> flip qpcTime
    std::unordered_map<uint32_t, uint64_t> mLastFlipTimeByHead;

    void HandleNvidiaDisplayDriverEvent(EVENT_RECORD* const pEventRecord, PMTraceConsumer* const pmConsumer);
    void ApplyFlipDelay(PresentEvent* present, uint32_t threadId);

    uint32_t mLastFlipToken = 0;
};