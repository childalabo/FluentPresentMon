// Copyright (C) 2026 Intel Corporation
// SPDX-License-Identifier: MIT
#include "Localization.h"

#include <winrt/Microsoft.Windows.ApplicationModel.Resources.h>
#include <winrt/Windows.Foundation.Collections.h>

#include <nlohmann/json.hpp>

#include <fstream>
#include <mutex>
#include <stdexcept>
#include <string>

namespace
{
    namespace resources = winrt::Microsoft::Windows::ApplicationModel::Resources;

    constexpr auto SettingsFileName = "ui-settings.json";
    constexpr auto LanguageSetting = "language";
    std::string ResourceKey(std::string_view key)
    {
        auto const keepDots = key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.") == std::string_view::npos;
        std::string result;
        result.reserve(key.size());
        for (auto const character : key)
        {
            auto const isAlpha = (character >= 'a' && character <= 'z') || (character >= 'A' && character <= 'Z');
            auto const isDigit = character >= '0' && character <= '9';
            if (isAlpha || isDigit || character == '_')
            {
                result += character;
            }
            else if (keepDots && character == '.')
            {
                result += '/';
            }
            else
            {
                result += '_';
            }
        }
        return result;
    }

    struct ResourceState
    {
        resources::ResourceManager Manager{ nullptr };
        resources::ResourceMap Map{ nullptr };
        resources::ResourceContext Context{ nullptr };
        std::string Language;
    };

    std::mutex& StateMutex()
    {
        static std::mutex mutex;
        return mutex;
    }

    resources::ResourceContext CreateContext(const resources::ResourceManager& manager, const std::string& language)
    {
        auto context = manager.CreateResourceContext();
        if (!language.empty()) context.QualifierValues().Insert(L"Language", winrt::to_hstring(language));
        return context;
    }

    // Callers must hold StateMutex().
    ResourceState& State()
    {
        static ResourceState state;
        if (!state.Manager)
        {
            // Open the app's default PRI explicitly. MRT Core's single-string ResourceLoader
            // constructor takes a PRI file name, not a resource map name.
            auto manager = resources::ResourceManager(resources::ResourceLoader::GetDefaultResourceFilePath());
            state.Map = manager.MainResourceMap().GetSubtree(L"Resources");
            state.Context = CreateContext(manager, state.Language);
            state.Manager = manager;
        }
        return state;
    }

    void ReplaceAll(std::string& text, const std::string& token, const std::string& value)
    {
        size_t position = 0;
        while ((position = text.find(token, position)) != std::string::npos)
        {
            text.replace(position, token.size(), value);
            position += value.size();
        }
    }
}

namespace pmon::ui::localization
{
    winrt::hstring Text(std::string_view key)
    {
        auto const fallback = winrt::to_hstring(std::string{ key });
        if (key.empty()) return {};
        try
        {
            std::lock_guard lock{ StateMutex() };
            auto& state = State();
            auto const candidate = state.Map.TryGetValue(winrt::to_hstring(ResourceKey(key)), state.Context);
            if (!candidate) return fallback;
            auto const localized = candidate.ValueAsString();
            return localized.empty() ? fallback : localized;
        }
        catch (...)
        {
            return fallback;
        }
    }

    void SetLanguage(const std::string& tag)
    {
        std::lock_guard lock{ StateMutex() };
        try
        {
            auto& state = State();
            state.Context = CreateContext(state.Manager, tag);
            state.Language = tag;
        }
        catch (...)
        {
            // Resources are unavailable; lookups keep falling back to the English keys.
        }
    }

    std::string Language()
    {
        std::lock_guard lock{ StateMutex() };
        try { return State().Language; }
        catch (...) { return {}; }
    }

    std::string LoadLanguagePreference(const std::filesystem::path& dataDirectory) noexcept
    {
        try
        {
            std::ifstream input{ dataDirectory / SettingsFileName, std::ios::binary };
            if (!input) return {};
            auto const settings = nlohmann::json::parse(input, nullptr, false);
            if (!settings.is_object()) return {};
            auto const found = settings.find(LanguageSetting);
            return found != settings.end() && found->is_string() ? found->get<std::string>() : std::string{};
        }
        catch (...)
        {
            return {};
        }
    }

    void SaveLanguagePreference(const std::filesystem::path& dataDirectory, const std::string& tag)
    {
        auto const path = dataDirectory / SettingsFileName;
        auto settings = nlohmann::json::object();
        {
            std::ifstream input{ path, std::ios::binary };
            if (input) {
                auto existing = nlohmann::json::parse(input, nullptr, false);
                if (existing.is_object()) settings = std::move(existing);
            }
        }
        settings[LanguageSetting] = tag;
        std::filesystem::create_directories(dataDirectory);
        std::ofstream output{ path, std::ios::binary | std::ios::trunc };
        if (!output) throw std::runtime_error("Unable to save UI settings.");
        output << settings.dump(2);
    }

    winrt::hstring Format(std::string_view key, std::initializer_list<std::string> values)
    {
        auto result = winrt::to_string(Text(key));
        size_t index = 0;
        for (const auto& value : values)
        {
            ReplaceAll(result, "{" + std::to_string(index++) + "}", value);
        }
        return winrt::to_hstring(result);
    }
}
