// Copyright (C) 2026 Intel Corporation
// SPDX-License-Identifier: MIT
#include "CppUnitTest.h"
#include "../PresentData/PresentMonTraceConsumer.hpp"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace PresentDataTests
{
    TEST_CLASS(NvFlipTimeTests)
    {
        static constexpr uint64_t eventTime_ = 0x1'FFFF'FF00ull;
        static constexpr uint64_t wrap_ = 1ull << 32;
    public:
        TEST_METHOD(KeepsScheduledFlipTime)
        {
            // crosses a 32-bit boundary
            Assert::AreEqual(eventTime_ + 83'333, CorrectNvFlipTime(eventTime_ + 83'333, eventTime_));
            Assert::AreEqual(eventTime_, CorrectNvFlipTime(eventTime_, eventTime_));
        }
        TEST_METHOD(KeepsFlipTimeBeforeEvent)
        {
            Assert::AreEqual(eventTime_ - 3'400, CorrectNvFlipTime(eventTime_ - 3'400, eventTime_));
        }
        TEST_METHOD(RemovesExtraWrapAround)
        {
            Assert::AreEqual(eventTime_ - 3'400, CorrectNvFlipTime(eventTime_ - 3'400 + wrap_, eventTime_));
        }
    };
}
