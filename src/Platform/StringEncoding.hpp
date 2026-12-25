#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "Platform/WinRT.hpp"
#include <Windows.h>
#include <stdexcept>
#include <string>

namespace jsrf::port {
inline std::wstring ToWide(Platform::String^ value) {
    return value ? std::wstring(value->Data(), value->Length()) : std::wstring();
}
inline std::string ToUtf8(Platform::String^ value) {
    if (!value || value->Length() == 0) return {};
    const int length = WideCharToMultiByte(CP_UTF8, 0, value->Data(), static_cast<int>(value->Length()),
                                           nullptr, 0, nullptr, nullptr);
    if (length <= 0) return "<text conversion failed>";
    std::string result(static_cast<std::size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, value->Data(), static_cast<int>(value->Length()),
                        result.data(), length, nullptr, nullptr);
    return result;
}
inline std::wstring ToWide(const std::string& value) {
    if (value.empty()) return {};
    const int length = MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
    if (length <= 0) return L"<text conversion failed>";
    std::wstring result(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), length);
    return result;
}
inline Platform::String^ ToPlatform(const std::wstring& value) {
    return ref new Platform::String(value.c_str(), static_cast<unsigned int>(value.size()));
}
inline Platform::String^ ToPlatform(const std::string& value) {
    if (value.empty()) return ref new Platform::String();
    const int length = MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0);
    if (length <= 0) throw std::runtime_error("Invalid UTF-8 text");
    std::wstring result(static_cast<std::size_t>(length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), result.data(), length);
    return ToPlatform(result);
}
} // namespace jsrf::port
