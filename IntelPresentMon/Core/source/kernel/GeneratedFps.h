// Copyright (C) 2026 Intel Corporation
// SPDX-License-Identifier: MIT
#pragma once
#include "OverlaySpec.h"
#include "../infra/Logging.h"
#include "../pmon/PresentMon.h"
#include "../pmon/metric/MetricFetcher.h"
#include <PresentMonAPIWrapper/PresentMonAPIWrapper.h>
#include <array>
#include <chrono>
#include <optional>
#include <string>

namespace p2c::kern
{
    // Measures the frame rates after external frame generation.  Tools such as Lossless Scaling present the
    // generated frames from their own process, so that process is tracked in addition to the target.
    class GeneratedFps
    {
    public:
        static constexpr size_t metricCount = 2;

        explicit GeneratedFps(pmon::PresentMon& pm) : pm_{ pm } {}
        static std::array<QualifiedMetric, metricCount> GetMetrics()
        {
            return {
                QualifiedMetric{ .metricId = PM_METRIC_PRESENTED_FPS, .statId = PM_STAT_AVG },
                QualifiedMetric{ .metricId = PM_METRIC_DISPLAYED_FPS, .statId = PM_STAT_AVG },
            };
        }
        void Configure(bool enabled, double winSizeMs, double metricOffsetMs)
        {
            enabled_ = enabled;
            if (!enabled_) {
                Stop_();
                requestedPid_.reset();
                query_ = {};
                return;
            }
            const auto metrics = GetMetrics();
            elements_ = {
                PM_QUERY_ELEMENT{ .metric = (PM_METRIC)metrics[0].metricId, .stat = (PM_STAT)metrics[0].statId },
                PM_QUERY_ELEMENT{ .metric = (PM_METRIC)metrics[1].metricId, .stat = (PM_STAT)metrics[1].statId },
                PM_QUERY_ELEMENT{ .metric = PM_METRIC_PRESENT_RUNTIME, .stat = PM_STAT_MID_POINT },
            };
            query_ = pm_.GetSession().RegisterDynamicQuery(elements_, winSizeMs, metricOffsetMs);
            blobs_ = query_.MakeBlobContainer(maxSwapChains_);
            if (!tracker_) {
                ClearText_();
            }
        }
        bool IsEnabled() const
        {
            return enabled_;
        }
        // set the process that presents the generated frames, or nothing if there is none
        void SetProcess(std::optional<uint32_t> pid)
        {
            const auto now = Clock_::now();
            // retry periodically if tracking failed or was lost
            const auto settled = !pid || tracker_ || now - lastAttempt_ < std::chrono::seconds{ 2 };
            if (!enabled_ || (pid == requestedPid_ && settled)) {
                return;
            }
            lastAttempt_ = now;
            requestedPid_ = pid;
            Stop_();
            if (pid) {
                try {
                    tracker_ = pm_.GetSession().TrackProcess(*pid);
                    trackingStart_ = now;
                    pmlog_info(std::format("Tracking frame generation output of pid {}", *pid));
                }
                catch (...) {
                    pmlog_warn(std::format("Failed to track frame generation output of pid {}", *pid));
                }
            }
        }
        void Populate(uint64_t timestamp)
        {
            if (!enabled_ || !tracker_) {
                return;
            }
            try {
                query_.PollWithTimestamp(tracker_, blobs_, timestamp);
            }
            catch (...) {
                pmlog_warn("Lost frame generation output");
                Stop_();
                return;
            }
            const auto now = Clock_::now();
            if (const auto* pOutput = FindOutput_(now)) {
                for (size_t i = 0; i < metricCount; ++i) {
                    // a missing value is reported as zero
                    if (const auto value = *reinterpret_cast<const double*>(pOutput + elements_[i].dataOffset); value > 0.) {
                        text_[i] = Format_((float)value);
                        lastValueTime_[i] = now;
                    }
                }
            }
            // bridge short gaps, e.g. when the output is recreated
            for (size_t i = 0; i < metricCount; ++i) {
                if (now - lastValueTime_[i] > std::chrono::seconds{ 1 }) {
                    text_[i] = noValue_;
                }
            }
        }
        std::wstring* GetText(size_t metricIndex)
        {
            return &text_[metricIndex];
        }
    private:
        using Clock_ = std::chrono::steady_clock;
        // The process has more swap chains than its output: the settings window (D3D9 when made with WPF), and
        // the frames of a Windows.Graphics.Capture session, which are reported without a runtime.
        const uint8_t* FindOutput_(Clock_::time_point now)
        {
            const uint8_t* pFallback = nullptr;
            for (const auto* pBlob : blobs_) {
                // swap chains are sorted by their number of frames
                const auto runtime = *reinterpret_cast<const int32_t*>(pBlob + elements_[2].dataOffset);
                if (runtime == PM_GRAPHICS_RUNTIME_DXGI) {
                    foundDxgi_ = true;
                    return pBlob;
                }
                if (!pFallback) {
                    pFallback = pBlob;
                }
            }
            // tools that do not present with DXGI (e.g. Vulkan)
            return !foundDxgi_ && now - trackingStart_ > std::chrono::seconds{ 3 } ? pFallback : nullptr;
        }
        static std::wstring Format_(float value)
        {
            struct ValueFetcher : pmon::met::MetricFetcher
            {
                std::optional<float> ReadValue() override { return value; }
                float value = 0.f;
            } fetcher;
            fetcher.value = value;
            return fetcher.ReadStringValue();
        }
        void Stop_()
        {
            tracker_.Reset();
            foundDxgi_ = false;
            ClearText_();
        }
        void ClearText_()
        {
            text_.fill(noValue_);
            lastValueTime_ = {};
        }
        static constexpr const wchar_t* noValue_ = L"-";
        static constexpr uint32_t maxSwapChains_ = 8;
        pmon::PresentMon& pm_;
        std::array<PM_QUERY_ELEMENT, metricCount + 1> elements_{};
        pmapi::DynamicQuery query_;
        pmapi::BlobContainer blobs_;
        pmapi::ProcessTracker tracker_;
        std::optional<uint32_t> requestedPid_;
        std::array<std::wstring, metricCount> text_;
        std::array<Clock_::time_point, metricCount> lastValueTime_{};
        Clock_::time_point trackingStart_{};
        Clock_::time_point lastAttempt_{};
        bool foundDxgi_ = false;
        bool enabled_ = false;
    };
}
