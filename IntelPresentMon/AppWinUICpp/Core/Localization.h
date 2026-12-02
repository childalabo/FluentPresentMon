// Copyright (C) 2026 Intel Corporation
// SPDX-License-Identifier: MIT
#pragma once

#include <winrt/base.h>

#include <filesystem>
#include <initializer_list>
#include <string>
#include <string_view>

namespace pmon::ui::localization
{
    winrt::hstring Text(std::string_view key);
    winrt::hstring Format(std::string_view key, std::initializer_list<std::string> values);

    // UI language override as a BCP-47 tag such as "ja-JP" or "en-US".
    // An empty tag follows the Windows display language.
    void SetLanguage(const std::string& tag);
    std::string Language();

    // The language preference is stored in ui-settings.json inside the data directory.
    std::string LoadLanguagePreference(const std::filesystem::path& dataDirectory) noexcept;
    void SaveLanguagePreference(const std::filesystem::path& dataDirectory, const std::string& tag);
}
