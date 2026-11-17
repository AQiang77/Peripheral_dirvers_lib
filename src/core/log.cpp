#include <pdl/core/log.hpp>

#include <atomic>
#include <cstddef>
#include <cstdarg>
#include <cstdio>

namespace
{
constexpr std::size_t kMessageBufferSize = 256;

const char *fileName(const char *path) noexcept
{
    if (path == nullptr)
        return "unknown";

    const char *name = path;
    for (const char *cursor = path; *cursor != '\0'; ++cursor)
    {
        if (*cursor == '/' || *cursor == '\\')
            name = cursor + 1;
    }
    return name;
}

char levelTag(pdl::log::Level level) noexcept
{
    switch (level)
    {
    case pdl::log::Level::debug:
        return 'D';
    case pdl::log::Level::info:
        return 'I';
    case pdl::log::Level::warning:
        return 'W';
    case pdl::log::Level::error:
        return 'E';
    }

    return '?';
}

void defaultSink(
    pdl::log::Level level,
    const char *file,
    int line,
    const char *message)
{
    std::printf("[%c][%s][%d]+%s\n", levelTag(level), fileName(file), line, message);
}

std::atomic<pdl::log::Sink> currentSink{defaultSink};
}

namespace pdl::log
{
void setSink(Sink sink) noexcept
{
    currentSink.store(sink != nullptr ? sink : defaultSink);
}

void write(
    Level level,
    const char *file,
    int line,
    const char *format,
    ...) noexcept
{
    if (format == nullptr)
        return;

    char message[kMessageBufferSize]{};
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(message, sizeof(message), format, arguments);
    va_end(arguments);

    currentSink.load()(level, file, line, message);
}
}
