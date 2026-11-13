#pragma once

#include <cstdint>

namespace pdl::log
{
enum class Level : std::uint8_t
{
    debug,
    info,
    warning,
    error,
};

using Sink = void (*)(Level level, const char *file, int line, const char *message);

// Passing nullptr restores the default stdout sink.
void setSink(Sink sink) noexcept;

#if defined(__GNUC__)
#define PDL_PRINTF_FORMAT(format_index, first_argument) \
    __attribute__((format(printf, format_index, first_argument)))
#else
#define PDL_PRINTF_FORMAT(format_index, first_argument)
#endif

void write(Level level, const char *file, int line, const char *format, ...) noexcept
    PDL_PRINTF_FORMAT(4, 5);
}

#ifndef PDL_LOG_ENABLED
#define PDL_LOG_ENABLED 1
#endif

#define PDL_LOG_LEVEL_NONE 0
#define PDL_LOG_LEVEL_ERROR 1
#define PDL_LOG_LEVEL_WARNING 2
#define PDL_LOG_LEVEL_INFO 3
#define PDL_LOG_LEVEL_DEBUG 4

#ifndef PDL_LOG_LEVEL
#if PDL_LOG_ENABLED
#define PDL_LOG_LEVEL PDL_LOG_LEVEL_INFO
#else
#define PDL_LOG_LEVEL PDL_LOG_LEVEL_NONE
#endif
#endif

#if PDL_LOG_LEVEL < PDL_LOG_LEVEL_NONE || PDL_LOG_LEVEL > PDL_LOG_LEVEL_DEBUG
#error "PDL_LOG_LEVEL must be between PDL_LOG_LEVEL_NONE and PDL_LOG_LEVEL_DEBUG"
#endif

#if PDL_LOG_ENABLED && PDL_LOG_LEVEL >= PDL_LOG_LEVEL_ERROR
#define PDL_LOGE(...) \
    ::pdl::log::write(::pdl::log::Level::error, __FILE__, __LINE__, __VA_ARGS__)
#else
#define PDL_LOGE(...) ((void)0)
#endif

#if PDL_LOG_ENABLED && PDL_LOG_LEVEL >= PDL_LOG_LEVEL_WARNING
#define PDL_LOGW(...) \
    ::pdl::log::write(::pdl::log::Level::warning, __FILE__, __LINE__, __VA_ARGS__)
#else
#define PDL_LOGW(...) ((void)0)
#endif

#if PDL_LOG_ENABLED && PDL_LOG_LEVEL >= PDL_LOG_LEVEL_INFO
#define PDL_LOGI(...) \
    ::pdl::log::write(::pdl::log::Level::info, __FILE__, __LINE__, __VA_ARGS__)
#else
#define PDL_LOGI(...) ((void)0)
#endif

#if PDL_LOG_ENABLED && PDL_LOG_LEVEL >= PDL_LOG_LEVEL_DEBUG
#define PDL_LOGD(...) \
    ::pdl::log::write(::pdl::log::Level::debug, __FILE__, __LINE__, __VA_ARGS__)
#else
#define PDL_LOGD(...) ((void)0)
#endif

// Backward-compatible alias. New code should use an explicit level.
#define PDL_LOG(...) PDL_LOGI(__VA_ARGS__)

#undef PDL_PRINTF_FORMAT
