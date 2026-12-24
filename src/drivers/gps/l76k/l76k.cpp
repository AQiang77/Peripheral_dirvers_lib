#include <pdl/drivers/gps/l76k/l76k.hpp>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <pdl/core/log.hpp>

namespace
{
    using namespace pdl::gps;

    int hex(char c)
    {
        if (c >= '0' && c <= '9')
            return c - '0';
        if (c >= 'A' && c <= 'F')
            return c - 'A' + 10;
        if (c >= 'a' && c <= 'f')
            return c - 'a' + 10;
        return -1;
    }
    bool integer(const char *s, unsigned &v, unsigned maximum)
    {
        if (!*s)
            return false;
        v = 0;
        for (; *s; ++s)
        {
            if (*s < '0' || *s > '9')
                return false;
            const auto digit = static_cast<unsigned>(*s - '0');
            if (digit > maximum || v > (maximum - digit) / 10)
                return false;
            v = v * 10 + digit;
        }
        return true;
    }
    bool number(const char *s, double &v, double minimum, double maximum)
    {
        v = unavailable;
        if (!*s)
            return true;
        const char *p = s;
        if (*p == '-')
            ++p;
        bool digit = false, dot = false;
        for (; *p; ++p)
        {
            if (*p == '.' && !dot)
                dot = true;
            else if (*p >= '0' && *p <= '9')
                digit = true;
            else
                return false;
        }
        if (!digit)
            return false;
        v = std::strtod(s, nullptr);
        return std::isfinite(v) && v >= minimum && v <= maximum;
    }
    bool timeOf(const char *s, UtcTime &t)
    {
        if (!*s)
            return true;
        const auto size = std::strlen(s);
        if (size < 6 || (size > 6 && (s[6] != '.' || size < 8 || size > 10)))
            return false;
        for (std::size_t i = 0; i < size; ++i)
            if (i != 6 && (s[i] < '0' || s[i] > '9'))
                return false;
        t.hour = static_cast<std::uint8_t>((s[0] - '0') * 10 + s[1] - '0');
        t.minute = static_cast<std::uint8_t>((s[2] - '0') * 10 + s[3] - '0');
        t.second = static_cast<std::uint8_t>((s[4] - '0') * 10 + s[5] - '0');
        if (t.hour > 23 || t.minute > 59 || t.second > 59)
            return false;
        unsigned scale = 100;
        for (std::size_t i = 7; i < size; ++i, scale /= 10)
            t.millisecond += static_cast<std::uint16_t>((s[i] - '0') * scale);
        t.valid = true;
        return true;
    }
    bool dateOf(unsigned year, unsigned month, unsigned day, UtcDate &date)
    {
        static constexpr unsigned days[]{31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
        if (year < 1980 || year > 9999 || month < 1 || month > 12 || day < 1)
            return false;
        const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
        if (day > days[month - 1] + (month == 2 && leap ? 1u : 0u))
            return false;
        date = {true, static_cast<std::uint16_t>(year), static_cast<std::uint8_t>(month),
                static_cast<std::uint8_t>(day)};
        return true;
    }
    bool rmcDate(const char *s, UtcDate &date)
    {
        if (!*s)
            return true;
        unsigned raw;
        if (std::strlen(s) != 6 || !integer(s, raw, 999999))
            return false;
        const auto yy = raw % 100;
        // NMEA has only two year digits; use the conventional 1980..2079 window.
        return dateOf(yy >= 80 ? 1900 + yy : 2000 + yy, raw / 100 % 100, raw / 10000, date);
    }
    bool coordinate(const char *s, const char *hemisphere, bool latitude, double &result)
    {
        if (!*s)
            return !*hemisphere;
        const auto digits = latitude ? 4u : 5u;
        if (std::strlen(s) < digits || (s[digits] != '\0' && s[digits] != '.'))
            return false;
        for (unsigned i = 0; i < digits; ++i)
            if (s[i] < '0' || s[i] > '9')
                return false;
        double raw;
        if (!number(s, raw, 0, 18060) || !*hemisphere || hemisphere[1])
            return false;
        const auto degrees = static_cast<unsigned>(raw / 100);
        const double minutes = raw - degrees * 100;
        if (minutes >= 60 || degrees > (latitude ? 90u : 180u) ||
            (degrees == (latitude ? 90u : 180u) && minutes != 0))
            return false;
        const bool negative = hemisphere[0] == (latitude ? 'S' : 'W');
        if (!negative && hemisphere[0] != (latitude ? 'N' : 'E'))
            return false;
        result = (degrees + minutes / 60) * (negative ? -1 : 1);
        return true;
    }
    bool positionOf(char **f, Position &position, bool required)
    {
        return coordinate(f[0], f[1], true, position.latitude_deg) &&
               coordinate(f[2], f[3], false, position.longitude_deg) &&
               (!required || (std::isfinite(position.latitude_deg) && std::isfinite(position.longitude_deg)));
    }
    bool oneOf(const char *s, const char *choices)
    {
        return s[0] && !s[1] && std::strchr(choices, s[0]);
    }
    int constellation(const char *talker)
    {
        if (talker[0] == 'G' && talker[1] == 'P')
            return 0;
        if (talker[0] == 'G' && talker[1] == 'L')
            return 1;
        if ((talker[0] == 'B' && talker[1] == 'D') ||
            (talker[0] == 'G' && talker[1] == 'B'))
            return 2;
        return -1;
    }
}

namespace pdl::gps
{
    L76k::L76k(UartDevice &device) noexcept : device_(device) {}
    void L76k::resetData() noexcept
    {
        collecting_ = false;
        length_ = 0;
        // Reconstruct in place: avoid multi-kilobyte aggregate temporaries on MCU stacks.
        new (&data_) L76kData{};
        for (auto &pending : gsv_pending_)
            new (&pending) GsvAssembly{};
    }
    Status L76k::initialize()
    {
        if (initialized_)
            return Status::already_initialized;
        const auto status = device_.initialize();
        if (isError(status))
            return status;
        resetData();
        new (&statistics_) L76kStatistics{};
        initialized_ = true;
        PDL_LOGI("L76K UART initialized at %lu bps", static_cast<unsigned long>(baudrate()));
        return Status::ok;
    }
    Status L76k::deinitialize()
    {
        if (!initialized_)
            return Status::not_initialized;
        const auto status = device_.deinitialize();
        if (isOk(status))
        {
            initialized_ = false;
            resetData();
        }
        return status;
    }
    bool L76k::isInitialized() const noexcept { return initialized_; }
    const L76kData &L76k::data() const noexcept { return data_; }
    const L76kStatistics &L76k::statistics() const noexcept { return statistics_; }
    std::uint32_t L76k::baudrate() const noexcept { return device_.baudrate(); }

    Status L76k::read(L76kData &data, std::uint32_t timeout_ms)
    {
        if (!initialized_)
            return Status::not_initialized;
        if (!timeout_ms)
            return Status::invalid_argument;
        std::uint8_t bytes[256];
        std::size_t count = 0;
        auto status = device_.read(bytes, sizeof(bytes), count, timeout_ms);
        if (isError(status))
            return status;
        if (count > sizeof(bytes))
            return Status::io_error;
        if (!count)
            return Status::timeout;
        status = feed(bytes, count);
        if (isOk(status))
            data = data_;
        return status;
    }

    Status L76k::feed(const std::uint8_t *bytes, std::size_t size)
    {
        if (!initialized_)
            return Status::not_initialized;
        if (!bytes || !size)
            return Status::invalid_argument;
        statistics_.received_bytes += static_cast<std::uint32_t>(size);
        statistics_.last_rx_size = static_cast<std::uint8_t>(size < statistics_.last_rx.size() ? size : statistics_.last_rx.size());
        std::memcpy(statistics_.last_rx.data(), bytes, statistics_.last_rx_size);
        bool updated = false;
        for (std::size_t i = 0; i < size; ++i)
        {
            const char c = static_cast<char>(bytes[i]);
            if (c == '$')
            {
                collecting_ = true;
                length_ = 0;
            }
            else if (collecting_ && c == '\n')
            {
                collecting_ = false;
                if (length_ && line_[length_ - 1] == '\r')
                    --length_;
                line_[length_] = '\0';
                ++statistics_.framed_sentences;
                const auto status = parseSentence();
                if (status == Status::ok)
                {
                    ++statistics_.published_records;
                    updated = true;
                }
                else if (status == Status::invalid_data)
                {
                    ++statistics_.malformed_sentences;
                    statistics_.last_malformed[0] = '$';
                    std::memcpy(statistics_.last_malformed.data() + 1, line_.data(), length_ + 1);
                }
                else if (status == Status::unsupported)
                {
                    ++statistics_.unsupported_sentences;
                    statistics_.last_unsupported[0] = '$';
                    std::memcpy(statistics_.last_unsupported.data() + 1, line_.data(), length_ + 1);
                }
            }
            else if (collecting_)
            {
                if (length_ + 1 >= line_.size())
                {
                    ++statistics_.overflows;
                    collecting_ = false;
                }
                else
                    line_[length_++] = c;
            }
        }
        return updated ? Status::ok : Status::busy;
    }

    Status L76k::parseSentence()
    {
        char *star = std::strchr(line_.data(), '*');
        if (!star || std::strlen(star) != 3 || hex(star[1]) < 0 || hex(star[2]) < 0)
            return Status::invalid_data;
        unsigned checksum = 0;
        for (char *p = line_.data(); p != star; ++p)
            checksum ^= static_cast<unsigned char>(*p);
        if (checksum != static_cast<unsigned>(hex(star[1]) * 16 + hex(star[2])))
        {
            ++statistics_.checksum_errors;
            return Status::busy;
        }
        ++statistics_.checksum_valid_sentences;
        const auto body_size = static_cast<std::size_t>(star - line_.data());
        std::memcpy(token_line_.data(), line_.data(), body_size);
        token_line_[body_size] = '\0';
        char *f[32]{};
        unsigned count = 1;
        f[0] = token_line_.data();
        for (char *p = token_line_.data(); *p; ++p)
        {
            if (*p != ',')
                continue;
            if (count == 32)
                return Status::invalid_data;
            *p = '\0';
            f[count++] = p + 1;
        }
        if (std::strlen(f[0]) != 5)
            return Status::unsupported;
        const int system = constellation(f[0]);
        if (system < 0 && std::strncmp(f[0], "GN", 2) != 0)
            return Status::unsupported;
        const char *type = f[0] + 2;
        Sentence sentence = Sentence::none;
        if (std::strcmp(type, "RMC") == 0)
        {
            if (count < 12)
                return Status::invalid_data;
            RmcData v{};
            if (!oneOf(f[2], "AVD") || (count > 12 && *f[12] && !oneOf(f[12], "ADEN")))
                return Status::invalid_data;
            v.status = *f[2];
            v.mode = count > 12 && *f[12] ? *f[12] : (v.status == 'V' ? 'N' : 'A');
            v.valid = v.status != 'V' && v.mode != 'N';
            if (!timeOf(f[1], v.utc) || !rmcDate(f[9], v.date) ||
                !positionOf(f + 3, v.position, v.valid) ||
                !number(f[7], v.speed_knots, 0, 100000) || !number(f[8], v.course_deg, 0, 359.999999))
                return Status::invalid_data;
            if (v.valid && (!v.utc.valid || !v.date.valid))
                return Status::invalid_data;
            if (!v.valid)
            {
                v.position = {};
                v.speed_knots = v.course_deg = unavailable;
            }
            v.speed_kmh = v.speed_knots * 1.852;
            v.received = true;
            data_.rmc = v;
            sentence = Sentence::rmc;
        }
        else if (std::strcmp(type, "GGA") == 0)
        {
            if (count < 15)
                return Status::invalid_data;
            GgaData v{};
            unsigned quality, used;
            if (!integer(f[6], quality, 6) || (quality != 0 && quality != 1 && quality != 2 && quality != 6) ||
                !integer(f[7], used, 99))
                return Status::invalid_data;
            v.quality = static_cast<std::uint8_t>(quality);
            v.satellites_used = static_cast<std::uint8_t>(used);
            v.valid = quality != 0;
            if (!timeOf(f[1], v.utc) || !positionOf(f + 2, v.position, v.valid) ||
                !number(f[8], v.hdop, 0, 9999) || !number(f[9], v.altitude_m, -100000, 100000) ||
                !number(f[11], v.geoid_separation_m, -100000, 100000) ||
                (*f[9] && std::strcmp(f[10], "M")) || (*f[11] && std::strcmp(f[12], "M")))
                return Status::invalid_data;
            if (v.valid && !v.utc.valid)
                return Status::invalid_data;
            if (!v.valid)
            {
                v.position = {};
                v.altitude_m = v.geoid_separation_m = unavailable;
            }
            v.received = true;
            data_.gga = v;
            sentence = Sentence::gga;
        }
        else if (std::strcmp(type, "GSA") == 0)
        {
            if (count < 18)
                return Status::invalid_data;
            GsaData v{};
            unsigned fix, id = system == 0 ? 1 : system == 1 ? 2
                                             : system == 2   ? 4
                                                             : 0;
            if (!oneOf(f[1], "AM") || !integer(f[2], fix, 3) || fix == 0 ||
                (count > 18 && *f[18] && !integer(f[18], id, 4)))
                return Status::invalid_data;
            int index = id == 1 ? 0 : id == 2 ? 1
                                  : id == 4   ? 2
                                              : -1;
            if (index < 0)
                return Status::unsupported;
            v.mode = *f[1];
            v.fix_type = static_cast<std::uint8_t>(fix);
            v.system_id = static_cast<std::uint8_t>(id);
            for (unsigned i = 0; i < 12; ++i)
            {
                unsigned satellite = 0;
                if (*f[i + 3] && (!integer(f[i + 3], satellite, 999) || satellite == 0))
                    return Status::invalid_data;
                v.satellite_ids[i] = static_cast<std::uint16_t>(satellite);
            }
            if (!number(f[15], v.pdop, 0, 99) || !number(f[16], v.hdop, 0, 99) ||
                !number(f[17], v.vdop, 0, 99))
                return Status::invalid_data;
            v.received = true;
            data_.gsa[index] = v;
            sentence = Sentence::gsa;
        }
        else if (std::strcmp(type, "GSV") == 0)
        {
            if (system < 0)
                return Status::unsupported;
            if (count < 4)
                return Status::invalid_data;
            unsigned total, part, visible;
            if (!integer(f[1], total, 9) || !total || !integer(f[2], part, total) || !part ||
                !integer(f[3], visible, 32) || total != (visible ? (visible + 3) / 4 : 1))
                return Status::invalid_data;
            const unsigned offset = (part - 1) * 4;
            const unsigned slots = visible > offset ? (visible - offset < 4 ? visible - offset : 4) : 0;
            // Accept compact groups and receivers that pad unused satellite slots
            // with four empty fields (also shown by TinyGPSPlus SatelliteTracker).
            // The optional NMEA 4.x SignalID is fixed to zero in L76K.
            const unsigned fields = 4 + slots * 4;
            const unsigned remainder = (count - 4) % 4;
            if (remainder > 1)
                return Status::invalid_data;
            const unsigned satellite_fields = count - remainder;
            if (satellite_fields < fields || satellite_fields > 20)
                return Status::invalid_data;
            for (unsigned i = fields; i < satellite_fields; ++i)
                if (*f[i])
                    return Status::invalid_data;
            if (remainder && std::strcmp(f[count - 1], "0"))
                return Status::invalid_data;
            auto pending = part == 1 ? GsvAssembly{} : gsv_pending_[system];
            if (part != 1 && (pending.next != part || pending.total != total ||
                              pending.data.satellites_visible != visible))
            {
                new (&gsv_pending_[system]) GsvAssembly{};
                return Status::invalid_data;
            }
            pending.total = static_cast<std::uint8_t>(total);
            pending.data.satellites_visible = static_cast<std::uint8_t>(visible);
            for (unsigned i = 0; i < slots; ++i)
            {
                auto &sat = pending.data.satellites[offset + i];
                unsigned id;
                char **s = f + 4 + i * 4;
                if (!integer(s[0], id, 999) || !id ||
                    !number(s[1], sat.elevation_deg, 0, 90) || !number(s[2], sat.azimuth_deg, 0, 359) ||
                    !number(s[3], sat.cn0_db_hz, 0, 99))
                    return Status::invalid_data;
                sat.id = static_cast<std::uint16_t>(id);
            }
            pending.next = static_cast<std::uint8_t>(part + 1);
            gsv_pending_[system] = pending;
            if (part != total)
                return Status::busy;
            pending.data.received = true;
            pending.data.satellite_count = static_cast<std::uint8_t>(visible);
            data_.gsv[system] = pending.data;
            new (&gsv_pending_[system]) GsvAssembly{};
            sentence = Sentence::gsv;
        }
        else if (std::strcmp(type, "VTG") == 0)
        {
            if (count < 9 || (count > 9 && *f[9] && !oneOf(f[9], "ADEN")))
                return Status::invalid_data;
            VtgData v{};
            if (!number(f[1], v.course_deg, 0, 359.999999) || !number(f[5], v.speed_knots, 0, 100000) ||
                !number(f[7], v.speed_kmh, 0, 185200) || std::strcmp(f[2], "T") ||
                std::strcmp(f[6], "N") || std::strcmp(f[8], "K"))
                return Status::invalid_data;
            v.mode = count > 9 && *f[9] ? *f[9] : 'A';
            v.valid = v.mode != 'N';
            if (!v.valid)
                v.course_deg = v.speed_knots = v.speed_kmh = unavailable;
            v.received = true;
            data_.vtg = v;
            sentence = Sentence::vtg;
        }
        else if (std::strcmp(type, "GLL") == 0)
        {
            if (count < 7 || !oneOf(f[6], "AV") ||
                (count > 7 && *f[7] && !oneOf(f[7], "ADEN")))
                return Status::invalid_data;
            GllData v{};
            v.valid = *f[6] == 'A' && !(count > 7 && *f[7] == 'N');
            if (!positionOf(f + 1, v.position, v.valid) || !timeOf(f[5], v.utc) ||
                (v.valid && !v.utc.valid))
                return Status::invalid_data;
            if (!v.valid)
                v.position = {};
            v.received = true;
            data_.gll = v;
            sentence = Sentence::gll;
        }
        else if (std::strcmp(type, "ZDA") == 0)
        {
            if (count < 7)
                return Status::invalid_data;
            ZdaData v{};
            unsigned day, month, year;
            if (!timeOf(f[1], v.utc) || !v.utc.valid || !integer(f[2], day, 31) ||
                !integer(f[3], month, 12) || !integer(f[4], year, 9999) ||
                !dateOf(year, month, day, v.date))
                return Status::invalid_data;
            v.received = true;
            data_.zda = v;
            sentence = Sentence::zda;
        }
        else
            return Status::unsupported;
        data_.last_sentence = sentence;
        ++data_.sequence;
        return Status::ok;
    }

    Status L76k::setBaudrate(std::uint32_t baudrate, std::uint32_t timeout_ms)
    {
        if (!initialized_)
            return Status::not_initialized;
        if (!timeout_ms)
            return Status::invalid_argument;
        constexpr std::uint32_t rates[]{4800, 9600, 19200, 38400, 57600, 115200};
        unsigned code = 0;
        while (code < 6 && rates[code] != baudrate)
            ++code;
        if (code == 6)
            return Status::invalid_argument;
        if (baudrate == device_.baudrate())
            return Status::ok;
        char command[32];
        const int body_size = std::snprintf(command, sizeof(command), "$PCAS01,%u", code);
        unsigned checksum = 0;
        for (int i = 1; i < body_size; ++i)
            checksum ^= static_cast<unsigned char>(command[i]);
        const int tail_size = std::snprintf(command + body_size, sizeof(command) - body_size, "*%02X\r\n", checksum);
        auto status = device_.write(reinterpret_cast<const std::uint8_t *>(command),
                                    static_cast<std::size_t>(body_size + tail_size), timeout_ms);
        // Even a failed/partial transmission can leave device state uncertain.
        resetData();
        if (isError(status))
            return status;
        status = device_.setBaudrate(baudrate);
        if (isOk(status))
            PDL_LOGI("L76K baud command sent; host now at %lu bps", static_cast<unsigned long>(baudrate));
        return status;
    }
}
