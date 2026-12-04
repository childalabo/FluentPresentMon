// Copyright (C) 2026 Intel Corporation
// SPDX-License-Identifier: MIT
#pragma once
#include "GeneratedMetric.h"
#include "OverlaySpec.h"
#include "../infra/Logging.h"
#include "../pmon/PresentMon.h"
#include "../pmon/metric/MetricFetcher.h"
#include <PresentMonAPIWrapper/PresentMonAPIWrapper.h>
#include <chrono>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace p2c::kern
{
    // Measures the frame rates after external frame generation.  Tools such as Lossless Scaling present the
    // generated frames from their own process, so that process is tracked in addition to the target.
    class GeneratedFps
    {
    public:
        explicit GeneratedFps(pmon::PresentMon& pm) : pm_{ pm } {}
        // set the metrics to measure, see GeneratedMetric.h
        void Configure(std::span<const QualifiedMetric> metrics, double winSizeMs, double metricOffsetMs)
        {
            elements_.clear();
            fetchers_.clear();
            if (metrics.empty()) {
                Stop_();
                requestedPid_.reset();
                query_ = {};
                return;
            }
            for (const auto& metric : metrics) {
                elements_.push_back({ .metric = GetSourceMetric(metric.metricId), .stat = (PM_STAT)metric.statId });
                fetchers_.push_back(std::make_shared<Fetcher_>());
            }
            elements_.push_back({ .metric = PM_METRIC_PRESENT_RUNTIME, .stat = PM_STAT_MID_POINT });
            query_ = pm_.GetSession().RegisterDynamicQuery(elements_, winSizeMs, metricOffsetMs);
            blobs_ = query_.MakeBlobContainer(maxSwapChains_);
        }
        // index refers to the metrics passed to Configure
        std::shared_ptr<pmon::met::MetricFetcher> GetFetcher(size_t index) const
        {
            return fetchers_.at(index);
        }
        // set the process that presents the generated frames, or nothing if there is none
        void SetProcess(std::optional<uint32_t> pid)
        {
            const auto now = Clock_::now();
            // retry periodically if tracking failed or was lost
            const auto settled = !pid || tracker_ || now - lastAttempt_ < std::chrono::seconds{ 2 };
            if (fetchers_.empty() || (pid == requestedPid_ && settled)) {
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
            if (!tracker_) {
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
                for (size_t i = 0; i < fetchers_.size(); ++i) {
                    // a missing value is reported as zero
                    if (const auto value = *reinterpret_cast<const double*>(pOutput + elements_[i].dataOffset); value > 0.) {
                        fetchers_[i]->value = (float)value;
                        fetchers_[i]->lastValueTime = now;
                    }
                }
            }
            // bridge short gaps, e.g. when the output is recreated
            for (auto& pFetcher : fetchers_) {
                if (now - pFetcher->lastValueTime > std::chrono::seconds{ 1 }) {
                    pFetcher->value.reset();
                }
            }
        }
    private:
        using Clock_ = std::chrono::steady_clock;
        struct Fetcher_ : pmon::met::MetricFetcher
        {
            std::optional<float> ReadValue() override { return value; }
            std::wstring ReadStringValue() override { return value ? MetricFetcher::ReadStringValue() : L"-"; }
            std::optional<float> value;
            Clock_::time_point lastValueTime{};
        };
        // The process has more swap chains than its output: the settings window (D3D9 when made with WPF), and
        // the frames of a Windows.Graphics.Capture session, which are reported without a runtime.
        const uint8_t* FindOutput_(Clock_::time_point now)
        {
            const uint8_t* pFallback = nullptr;
            for (const auto* pBlob : blobs_) {
                // swap chains are sorted by their number of frames
                const auto runtime = *reinterpret_cast<const int32_t*>(pBlob + elements_.back().dataOffset);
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
        void Stop_()
        {
            tracker_.Reset();
            foundDxgi_ = false;
            for (auto& pFetcher : fetchers_) {
                pFetcher->value.reset();
            }
        }
        static constexpr uint32_t maxSwapChains_ = 8;
        pmon::PresentMon& pm_;
        std::vector<PM_QUERY_ELEMENT> elements_; // one per fetcher, and the runtime
        std::vector<std::shared_ptr<Fetcher_>> fetchers_;
        pmapi::DynamicQuery query_;
        pmapi::BlobContainer blobs_;
        pmapi::ProcessTracker tracker_;
        std::optional<uint32_t> requestedPid_;
        Clock_::time_point trackingStart_{};
        Clock_::time_point lastAttempt_{};
        bool foundDxgi_ = false;
    };
}
